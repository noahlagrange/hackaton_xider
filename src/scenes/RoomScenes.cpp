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

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>
#include <vector>

#include <guillaume/theme.hpp>

#include <guillaume/entities/button.hpp>

#include <utility/graphic/color.hpp>
#include <utility/graphic/pose.hpp>

#include "AppContext.hpp"
#include "scenes/HomeScene.hpp"
#include "scenes/RoomInsideScene.hpp"
#include "scenes/RoomWidgets.hpp"

namespace app::scenes
{
	namespace entities = guillaume::entities;
	namespace theme	   = guillaume::theme;

	using guillaume::SchemeColorRole;
	using utility::graphic::Color32Bit;
	using utility::graphic::PoseF;
	using Axis	 = guillaume::entities::View::Axis;
	using Button = guillaume::entities::Button;
	using Glyph	 = guillaume::components::Glyph;
	using Entities = std::vector<std::shared_ptr<guillaume::ecs::Entity>>;
	using ui::makeButton;
	using ui::makeFixedText;
	using ui::makeNested;
	using ui::makePage;
	using ui::makeText;

	namespace
	{
		/// The name of each dimension, in the order of kFields.
		constexpr const char *kLabels[] = { "Largeur", "Longueur", "Hauteur" };
		/// The field of room::Dimensions each form row edits: 0 width,
		/// 1 length, 2 height.
		constexpr int room::Dimensions::*kFields[] = {
			&room::Dimensions::widthCentimetres,
			&room::Dimensions::lengthCentimetres,
			&room::Dimensions::heightCentimetres,
		};

		/// The accent color of the room tool: a dark cyan, readable under
		/// white text.
		const Color32Bit kAccent(0, 131, 143, 255);

		/// "Vue 2 / 4".
		std::string viewText(int view)
		{
			return "Vue " + std::to_string(view + 1) + " / "
				+ std::to_string(room::kViewCount);
		}
	}	 // namespace

	// --- RoomSetupScene ---------------------------------------------------

	// Build the title, the form (three dimension rows, the summary, the
	// buttons) and the 3D preview, from the dimensions of the context.
	void RoomSetupScene::onEnter(void)
	{
		_dimensions = context().room;
		_wallColor	= context().wallColor;
		_page		= makePage(*this);

		auto title	  = makeText(*this, _page, "Créer une salle",
								 theme::TypeRole::HeadlineMedium);
		auto subtitle = makeText(
			*this, _page,
			"Réglez les dimensions par pas de 25 cm (une case du "
			"quadrillage), puis confirmez.",
			theme::TypeRole::BodyMedium, SchemeColorRole::OnSurfaceVariant);

		// Form on the left, preview on the right.
		auto body = makeNested(*this, _page, Axis::Horizontal, 24.0f);
		auto form = makeNested(*this, body, Axis::Vertical, 10.0f);

		Entities formRows;
		for (std::size_t index = 0; index < _values.size(); ++index) {
			formRows.push_back(makeDimensionRow(form, index));
		}
		_summary = makeText(*this, form, room::describe(_dimensions),
							theme::TypeRole::BodySmall,
							SchemeColorRole::OnSurfaceVariant);
		formRows.push_back(makeWallColorRow(form));
		formRows.push_back(_summary);

		auto actions = makeNested(*this, form, Axis::Horizontal, 12.0f);
		actions->setFixedHeight(56.0f);
		actions->setEntities(
			{ makeButton(*this, actions, "Créer la salle", "check",
						 Button::Color::Filled,
						 [this]() {
							 // Blocks placed in another room may not fit.
							 if (!(context().room == _dimensions)) {
								 context().blocks.clear();
								 context().wallItems.clear();
							 }
							 context().room		 = _dimensions;
							 context().wallColor = _wallColor;
							 context().roomView	 = 0;
							 goToScene<RoomInsideScene>();
						 },
						 kAccent, Color32Bit(255, 255, 255, 255)),
			  makeButton(*this, actions, "Exemple getting-started", "widgets",
						 Button::Color::Text, [this]() {
							 goToScene<HomeScene>();
						 }) });
		formRows.push_back(actions);
		form->setEntities(formRows);

		// The preview has a fixed size: guillaume centres the page in front
		// of the camera before the model is measured, so a page that grew
		// afterwards would be off-centre.
		auto preview = makeNested(*this, body, Axis::Vertical, 8.0f);
		preview->setFixedWidth(250.0f).setFixedHeight(290.0f);
		entities::Mesh::Builder meshBuilder(getComponentRegistry(), *preview);
		_preview = meshBuilder.makeMesh(
			preview, room::writeModel(_dimensions, 0,
										room::paintedWalls(_wallColor)),
			room::kTexturePath);
		_preview->setFitSize(240.0f);
		preview->setEntities({ makeText(*this, preview, "Prévisualisation",
										theme::TypeRole::TitleSmall,
										SchemeColorRole::OnSurfaceVariant),
							   _preview });

		body->setEntities({ form, preview });
		_page->setEntities({ title, subtitle, body });
	}

	// Remove the widgets and forget the pointers kept to update them.
	void RoomSetupScene::onExit(void)
	{
		getEntityRegistry().clearEntities();
		_values = {};
		_summary.reset();
		_preview.reset();
		_page.reset();
	}

	// One row of the form: the name, -1 m, -25 cm, the value, +25 cm, +1 m.
	// The name and the value sit in boxes of fixed width, so the buttons of
	// the three rows line up. Each button changes the dimension, keeps it
	// within its limits and refreshes the form.
	std::shared_ptr<entities::View> RoomSetupScene::makeDimensionRow(
		const std::shared_ptr<entities::View> &parent, std::size_t index)
	{
		auto row = makeNested(*this, parent, Axis::Horizontal, 6.0f);
		// A button reserves much more height than it draws: a fixed height
		// keeps the rows close together.
		row->setFixedHeight(48.0f);

		// ±25 cm: filled accent; ±1 m: outlined, accent text.
		const auto step = [&](const char *label, int delta) {
			const bool small = std::abs(delta) == room::kCellCentimetres;
			auto button		 = makeButton(
				 *this, row, label, "",
				 small ? Button::Color::Filled : Button::Color::Outlined,
				 [this, index, delta]() {
					 _dimensions.*kFields[index] += delta;
					 _dimensions = room::clamp(_dimensions);
					 refresh();
				 },
				 small ? std::optional<Color32Bit>(kAccent) : std::nullopt,
				 small ? Color32Bit(255, 255, 255, 255) : kAccent);
			button->setSize(Button::Size::ExtraSmall);
			return button;
		};

		row->setEntities(
			{ makeFixedText(*this, row, 90.0f, kLabels[index],
							theme::TypeRole::TitleSmall),
			  step("-1 m", -100), step("-25 cm", -25),
			  makeFixedText(*this, row, 76.0f,
							room::formatMetres(_dimensions.*kFields[index]),
							theme::TypeRole::TitleMedium, &_values[index]),
			  step("+25 cm", 25), step("+1 m", 100) });
		return row;
	}

	// "Murs", then one button per color, painted in that color with dark
	// text. A click repaints the preview.
	std::shared_ptr<entities::View> RoomSetupScene::makeWallColorRow(
		const std::shared_ptr<entities::View> &parent)
	{
		auto row = makeNested(*this, parent, Axis::Horizontal, 6.0f);
		row->setFixedHeight(48.0f);

		Entities swatches { makeFixedText(*this, row, 90.0f, "Murs",
										  theme::TypeRole::TitleSmall) };
		for (int color = 0; color < room::kWallColorCount; ++color) {
			int red	  = 0;
			int green = 0;
			int blue  = 0;
			room::wallColorShade(color, red, green, blue);
			auto swatch = makeButton(
				*this, row, room::wallColorName(color), "", Button::Color::Filled,
				[this, color]() {
					_wallColor = color;
					refresh();
				},
				Color32Bit(static_cast<std::uint8_t>(red),
						   static_cast<std::uint8_t>(green),
						   static_cast<std::uint8_t>(blue), 255),
				Color32Bit(60, 60, 60, 255));
			swatch->setSize(Button::Size::ExtraSmall);
			swatches.push_back(swatch);
		}
		row->setEntities(swatches);
		return row;
	}

	// Show the new values and summary, and regenerate the preview.
	void RoomSetupScene::refresh(void)
	{
		for (std::size_t index = 0; index < _values.size(); ++index) {
			_values[index]->setContent(
				room::formatMetres(_dimensions.*kFields[index]));
		}

		const std::string path =
			room::writeModel(_dimensions, 0,
										room::paintedWalls(_wallColor));
		if (path.empty()) {
			_summary->setContent("Impossible d'écrire le modèle 3D");
			return;
		}
		_summary->setContent(room::describe(_dimensions));
		_preview->setMeshPath(path);
	}

	// --- RoomScene --------------------------------------------------------

	// Build the overview: the model on the left; on the right the sizes,
	// the blocks, the buttons and the camera hint.
	void RoomScene::onEnter(void)
	{
		const room::Dimensions &dimensions = context().room;
		_page							   = makePage(*this);

		auto title = makeText(
			*this, _page,
			"Salle " + room::formatMetres(dimensions.widthCentimetres) + " x "
				+ room::formatMetres(dimensions.lengthCentimetres) + " x "
				+ room::formatMetres(dimensions.heightCentimetres),
			theme::TypeRole::HeadlineSmall);

		auto body = makeNested(*this, _page, Axis::Horizontal, 32.0f);

		// Fixed size, for the same reason as the preview of the form.
		auto stage = makeNested(*this, body, Axis::Vertical, 0.0f);
		stage->setFixedWidth(420.0f).setFixedHeight(380.0f);
		entities::Mesh::Builder meshBuilder(getComponentRegistry(), *stage);
		_model = meshBuilder.makeMesh(
			stage,
			room::writeModel(dimensions, context().roomView, context().placed()),
			room::kTexturePath);
		_model->setFitSize(400.0f);
		stage->setEntities({ _model });

		auto side = makeNested(*this, body, Axis::Vertical, 12.0f);
		side->setFixedWidth(420.0f);
		auto sizes =
			makeText(*this, side, room::describe(dimensions),
					 theme::TypeRole::BodySmall, SchemeColorRole::OnSurfaceVariant);
		auto blocks = makeText(
			*this, side, room::describeBlocks(dimensions, context().blocks),
			theme::TypeRole::BodySmall, SchemeColorRole::OnSurfaceVariant);
		auto wallItems = makeText(
			*this, side, room::describeWallItems(context().wallItems),
			theme::TypeRole::BodySmall, SchemeColorRole::OnSurfaceVariant);
		_viewLabel = makeText(*this, side, viewText(context().roomView),
							  theme::TypeRole::LabelLarge);
		auto hint  = makeText(*this, side,
							  "Caméra : W/A/S/D, Q/E, flèches, clic droit.",
							  theme::TypeRole::BodySmall,
							  SchemeColorRole::OnSurfaceVariant);
		side->setEntities(
			{ sizes, blocks, wallItems, _viewLabel,
			  makeButton(*this, side, "Entrer dans la salle", "meeting_room",
						 Button::Color::Filled,
						 [this]() {
							 goToScene<RoomInsideScene>();
						 },
						 kAccent, Color32Bit(255, 255, 255, 255)),
			  makeButton(*this, side, "Tourner la vue", "rotate_right",
						 Button::Color::Tonal,
						 [this]() {
							 context().roomView = (context().roomView + 1)
								 % room::kViewCount;
							 showModel();
						 }),
			  makeButton(*this, side, "Modifier les dimensions", "edit",
						 Button::Color::Outlined,
						 [this]() {
							 goToScene<RoomSetupScene>();
						 }),
			  hint });

		body->setEntities({ stage, side });
		_page->setEntities({ title, body });
	}

	// Remove the widgets and forget the pointers kept to update them.
	void RoomScene::onExit(void)
	{
		getEntityRegistry().clearEntities();
		_viewLabel.reset();
		_model.reset();
		_page.reset();
	}

	// Show the model for the current view, and which view it is.
	void RoomScene::showModel(void)
	{
		const std::string path =
			room::writeModel(context().room, context().roomView, context().placed());
		if (path.empty()) {
			_viewLabel->setContent("Impossible d'écrire le modèle 3D");
			return;
		}
		_model->setMeshPath(path);
		_viewLabel->setContent(viewText(context().roomView));
	}

}	 // namespace app::scenes
