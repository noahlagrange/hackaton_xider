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

#include "scenes/RoomInsideScene.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <guillaume/theme.hpp>

#include <guillaume/components/bound.hpp>
#include <guillaume/components/transform.hpp>
#include <guillaume/entities/button.hpp>

#include <utility/graphic/pose.hpp>

#include "AppContext.hpp"
#include "scenes/RoomScenes.hpp"
#include "scenes/RoomWidgets.hpp"

namespace app::scenes
{
	namespace entities	 = guillaume::entities;
	namespace components = guillaume::components;
	namespace theme		 = guillaume::theme;

	using guillaume::SchemeColorRole;
	using utility::graphic::Color32Bit;
	using utility::graphic::PoseF;
	using utility::graphic::PositionF;
	using Axis	 = entities::View::Axis;
	using Button   = entities::Button;
	using Entities = std::vector<std::shared_ptr<guillaume::ecs::Entity>>;
	using ui::makeButton;
	using ui::makeIconOnly;
	using ui::makeNested;
	using ui::makeText;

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

	// Build the room at real scale and the panel, then ask the host for
	// the camera: the room is moved around it on the next frame.
	void RoomInsideScene::onEnter(void)
	{
		const room::Dimensions dimensions = room::clamp(context().room);
		_placed							  = false;

		// The cursor starts as a 50 cm cube against the far wall, in the
		// middle.
		_selected.reset();
		_selectedWall.reset();
		_wallMode	= false;
		_wall		= 0;
		_wallOffset = 0;
		_wallBottom = 0;
		_kind	= room::ItemKind::Cube;
		_turns	= 0;
		_size	= 2;
		_row	= 0;
		_column = (room::columnCount(dimensions) - _size) / 2;
		keepCursorInside();

		// 1. The room, with its blocks and the cursor. The OBJ is in metres:
		// a fit size equal to the longest of width and height, in
		// centimetres, scales it by 100, so 1 unit = 1 cm, the unit of the
		// widgets.
		room::Layout layout = context().placed();
		layout.cursor		= cursorBlock();
		entities::Mesh::Builder meshBuilder(getComponentRegistry(),
											getEntityRegistry());
		_room = meshBuilder.makeMesh(
			nullptr, room::writeModel(dimensions, room::kInsideView, layout),
			room::kTexturePath);
		// The walls are thick outside the room, so the model is wider.
		_room->setFitSize(static_cast<float>(
			std::max(dimensions.widthCentimetres + 2 * room::kWallThicknessCentimetres,
					 dimensions.heightCentimetres)));

		// 2. The panel.
		makePanel();

		// 3. Ask the host for the camera. guillaume places the room and
		// the panel in front of the camera after onEnter(); the first call
		// comes after that, and moves them.
		context().roomControls	 = true;
		context().panelRequested = false;
		context().roomTurn		 = 0.0f;
		context().onFrame = [this](const utility::graphic::ViewF &view) {
			if (!_placed) {
				placeAround(view);
				_placed = true;
			} else if (context().roomTurn != 0.0f) {
				// A/E and the mouse: the room turns around the viewer.
				turnRoom(view.getPose().getPosition(), context().roomTurn);
			}
			context().roomTurn = 0.0f;
			if (_placed && context().panelRequested) {
				// I: the panel comes back in front of the view.
				placePanel(view);
			}
			context().panelRequested = false;
		};
	}

	// Stop asking for the camera before the widgets go: the host must not
	// call a scene that is no longer active.
	void RoomInsideScene::onExit(void)
	{
		context().onFrame		 = nullptr;
		context().roomControls	 = false;
		context().panelRequested = false;
		getEntityRegistry().clearEntities();
		_position.reset();
		_status.reset();
		_walls.reset();
		_room.reset();
		_panel.reset();
	}

	// The panel, top to bottom: cursor position, objects, wall items, move
	// and size buttons, place and select buttons, counts, navigation. Icon-only buttons keep it
	// narrow: the side walls hide whatever is wider than the room.
	void RoomInsideScene::makePanel(void)
	{
		using Variant = entities::IconButton::Variant;

		entities::View::Builder panelBuilder(getComponentRegistry(),
											 getEntityRegistry());
		_panel = panelBuilder.makeColorView(
			nullptr, PoseF(),
			guillaume::getActiveColor(SchemeColorRole::Surface), {});
		_panel->setAxis(Axis::Vertical)
			.setCrossAxisAlignment(entities::View::CrossAxisAlignment::Start)
			.setSpacing(6.0f)
			.setPadding(16.0f)
			.setBorderRadius(20.0f);

		_position = makeText(*this, _panel, positionText(),
							 theme::TypeRole::BodySmall);

		// Choose the object, and turn it.
		auto kindRow = makeNested(*this, _panel, Axis::Horizontal, 4.0f);
		kindRow->setFixedHeight(44.0f);
		Entities kinds;
		for (int index = 0; index < room::kItemKindCount; ++index) {
			const auto kind = static_cast<room::ItemKind>(index);
			kinds.push_back(makeIconOnly(*this, kindRow,
										 room::itemInfo(kind).icon,
										 Variant::Outlined, [this, kind]() {
											 chooseKind(kind);
										 }));
		}
		kinds.push_back(makeIconOnly(*this, kindRow, "rotate_right",
									 Variant::Tonal, [this]() {
										 turnCursor();
									 }));
		kindRow->setEntities(kinds);

		// Choose a wall item, the wall, and the wall color.
		auto wallRow = makeNested(*this, _panel, Axis::Horizontal, 4.0f);
		wallRow->setFixedHeight(44.0f);
		Entities wallKinds;
		for (int index = 0; index < room::kWallKindCount; ++index) {
			const auto kind = static_cast<room::WallKind>(index);
			wallKinds.push_back(makeIconOnly(*this, wallRow,
											 room::wallItemInfo(kind).icon,
											 Variant::Outlined, [this, kind]() {
												 chooseWallKind(kind);
											 }));
		}
		wallKinds.push_back(makeIconOnly(*this, wallRow, "swap_horiz",
										 Variant::Tonal, [this]() {
											 nextWall();
										 }));
		wallKinds.push_back(makeIconOnly(
			*this, wallRow, "format_paint", Variant::Tonal, [this]() {
				context().wallColor =
					(context().wallColor + 1) % room::kWallColorCount;
				refresh();
			}));
		// Leave the room: overview, dimensions. At the end of this row, to
		// keep the panel low.
		wallKinds.push_back(makeIconOnly(*this, wallRow, "view_in_ar",
										 Variant::Standard, [this]() {
											 goToScene<RoomScene>();
										 }));
		wallKinds.push_back(makeIconOnly(*this, wallRow, "edit",
										 Variant::Standard, [this]() {
											 goToScene<RoomSetupScene>();
										 }));
		wallRow->setEntities(wallKinds);

		// Move the cursor one cell at a time, and change the size of a cube.
		auto moveRow = makeNested(*this, _panel, Axis::Horizontal, 4.0f);
		moveRow->setFixedHeight(44.0f);
		moveRow->setEntities(
			{ makeIconOnly(*this, moveRow, "arrow_back", Variant::Tonal,
						   [this]() {
							   moveCursor(-1, 0);
						   }),
			  makeIconOnly(*this, moveRow, "arrow_forward", Variant::Tonal,
						   [this]() {
							   moveCursor(1, 0);
						   }),
			  makeIconOnly(*this, moveRow, "arrow_upward", Variant::Tonal,
						   [this]() {
							   moveCursor(0, -1);
						   }),
			  makeIconOnly(*this, moveRow, "arrow_downward", Variant::Tonal,
						   [this]() {
							   moveCursor(0, 1);
						   }),
			  makeIconOnly(*this, moveRow, "remove", Variant::Outlined,
						   [this]() {
							   resizeCursor(-1);
						   }),
			  makeIconOnly(*this, moveRow, "add", Variant::Outlined,
						   [this]() {
							   resizeCursor(1);
						   }),
			  // Show or hide the 25 cm grid.
			  makeIconOnly(*this, moveRow, "grid_off", Variant::Tonal,
						   [this]() {
							   context().showGrid = !context().showGrid;
							   refresh();
						   }) });

		// Place, undo, clear; then select, delete, end the selection.
		auto blockRow = makeNested(*this, _panel, Axis::Horizontal, 4.0f);
		blockRow->setFixedHeight(48.0f);
		auto place	  = makeButton(*this, blockRow, "Poser", "add_box",
								   Button::Color::Filled,
								   [this]() {
									   placeBlock();
								   },
								   Color32Bit(0, 131, 143, 255),
								   Color32Bit(255, 255, 255, 255));
		blockRow->setEntities(
			{ place,
			  makeIconOnly(*this, blockRow, "undo", Variant::Outlined,
						   [this]() {
							   undo();
						   }),
			  makeIconOnly(*this, blockRow, "delete_sweep", Variant::Outlined,
						   [this]() {
							   _selected.reset();
							   _selectedWall.reset();
							   context().blocks.clear();
							   context().wallItems.clear();
							   refresh();
						   }),
			  // Select an object already placed, delete it, end the
			  // selection.
			  makeIconOnly(*this, blockRow, "navigate_before", Variant::Filled,
						   [this]() {
							   select(-1);
						   }),
			  makeIconOnly(*this, blockRow, "navigate_next", Variant::Filled,
						   [this]() {
							   select(1);
						   }),
			  makeIconOnly(*this, blockRow, "delete", Variant::Outlined,
						   [this]() {
							   deleteSelected();
						   }),
			  makeIconOnly(*this, blockRow, "done", Variant::Outlined,
						   [this]() {
							   deselect();
						   }) });

		_status = makeText(*this, _panel, statusText(),
						   theme::TypeRole::BodySmall,
						   SchemeColorRole::OnSurfaceVariant);
		_walls	= makeText(*this, _panel, wallsText(),
						   theme::TypeRole::BodySmall,
						   SchemeColorRole::OnSurfaceVariant);

		// The keys of the desktop host (see context().roomControls).
		auto keys = makeText(*this, _panel,
							 "Clavier : Z/Q/S/D marcher   A/E tourner   "
							 "Ctrl/Maj monter/descendre   I panneau",
							 theme::TypeRole::BodySmall,
							 SchemeColorRole::OnSurfaceVariant);

		_panel->setEntities({ _position, kindRow, wallRow, moveRow, blockRow,
							  _status, _walls, keys });
	}

	// Move the cursor, or the selected object.
	void RoomInsideScene::moveCursor(int columns, int rows)
	{
		edit([this, columns, rows]() {
			if (_wallMode) {
				// Up the wall is "away", like the far wall on the floor.
				_wallOffset += columns;
				_wallBottom -= rows;
				return;
			}
			_column += columns;
			_row += rows;
		});
	}

	// Resize a cube: the cursor, or the selected one.
	void RoomInsideScene::resizeCursor(int cells)
	{
		if (_wallMode || !room::isSizable(_kind)) {
			return;
		}
		edit([this, cells]() {
			_size += cells;
		});
	}

	// A new kind ends the selection and starts unturned.
	void RoomInsideScene::chooseKind(room::ItemKind kind)
	{
		_selected.reset();
		_selectedWall.reset();
		_wallMode = false;
		if (kind != _kind) {
			// A partition starts 1 m long, a cube and a column 50 cm wide.
			_size = kind == room::ItemKind::Partition ? 4 : 2;
		}
		_kind  = kind;
		_turns = 0;
		keepCursorInside();
		refresh();
	}

	// A wall item starts at its usual height: doors on the floor, windows
	// at 1 m, shelves at 1,50 m.
	void RoomInsideScene::chooseWallKind(room::WallKind kind)
	{
		_selected.reset();
		_selectedWall.reset();
		_wallMode	= true;
		_wallKind	= kind;
		_wallBottom = room::wallItemInfo(kind).bottomCells;
		keepCursorInside();
		refresh();
	}

	// The walls, clockwise: far, right, near, left.
	void RoomInsideScene::nextWall(void)
	{
		if (!_wallMode) {
			chooseWallKind(_wallKind);
		}
		edit([this]() {
			_wall = (_wall + 1) % room::kWallCount;
		});
	}

	// The last object, or the last wall item, goes.
	void RoomInsideScene::undo(void)
	{
		_selected.reset();
		_selectedWall.reset();
		if (_wallMode) {
			if (!context().wallItems.empty()) {
				context().wallItems.pop_back();
			}
		} else if (!context().blocks.empty()) {
			context().blocks.pop_back();
			room::settle(context().blocks);
		}
		refresh();
	}
	// Turning swaps the footprint of a long object such as the sofa, so it
	// may have to move back inside the room.
	void RoomInsideScene::turnCursor(void)
	{
		if (_wallMode) {
			return;
		}
		edit([this]() {
			_turns = (_turns + 1) % 4;
		});
	}

	// Remember the state, change it, keep it inside the room, then move the
	// selected object; undo everything when it does not fit there.
	void RoomInsideScene::edit(const std::function<void(void)> &change)
	{
		const int column = _column;
		const int row	 = _row;
		const int size	 = _size;
		const int turns	 = _turns;
		const int wall	 = _wall;
		const int offset = _wallOffset;
		const int bottom = _wallBottom;

		change();
		keepCursorInside();
		if ((_selected && !moveSelected())
			|| (_selectedWall && !moveSelectedWallItem())) {
			_column		= column;
			_row		= row;
			_size		= size;
			_turns		= turns;
			_wall		= wall;
			_wallOffset = offset;
			_wallBottom = bottom;
			refresh();
			_status->setContent("Impossible : l'objet ne rentre pas là");
			return;
		}
		refresh();
	}

	// Lift the selected object, let the others fall, put it down at the
	// cursor state. Its index does not change.
	bool RoomInsideScene::moveSelected(void)
	{
		std::vector<room::Block> others = context().blocks;
		others.erase(others.begin()
					 + static_cast<std::ptrdiff_t>(*_selected));
		room::settle(others);

		const auto landed =
			room::landing(context().room, others, cursorTemplate());
		if (!landed) {
			return false;
		}
		others.insert(others.begin() + static_cast<std::ptrdiff_t>(*_selected),
					  *landed);
		context().blocks = others;
		return true;
	}

	// Check the wall cursor against the other items, then put the selected
	// item there.
	bool RoomInsideScene::moveSelectedWallItem(void)
	{
		const room::WallItem item = wallTemplate();
		if (!room::fitsOnWall(context().room, context().wallItems, item,
							  _selectedWall)) {
			return false;
		}
		context().wallItems[*_selectedWall] = item;
		return true;
	}

	// Step through the objects (or the wall items, in wall mode) in the
	// order they were placed, and load the selected one into the cursor
	// state.
	void RoomInsideScene::select(int step)
	{
		if (_wallMode) {
			const auto &items = context().wallItems;
			if (items.empty()) {
				_status->setContent("Aucune porte, fenêtre ou étagère posée");
				return;
			}
			const auto count = static_cast<long>(items.size());
			long index		 = step > 0 ? 0 : count - 1;
			if (_selectedWall) {
				index =
					(static_cast<long>(*_selectedWall) + step + count) % count;
			}
			_selectedWall			   = static_cast<std::size_t>(index);
			const room::WallItem &item = items[*_selectedWall];
			_wallKind				   = item.kind;
			_wall					   = item.wall;
			_wallOffset				   = item.offset;
			_wallBottom				   = item.bottom;
			refresh();
			return;
		}

		const auto &blocks = context().blocks;
		if (blocks.empty()) {
			_status->setContent("Aucun objet posé à sélectionner");
			return;
		}

		const auto count = static_cast<long>(blocks.size());
		long index		 = step > 0 ? 0 : count - 1;
		if (_selected) {
			index = (static_cast<long>(*_selected) + step + count) % count;
		}
		_selected = static_cast<std::size_t>(index);

		const room::Block &block = blocks[*_selected];
		_column					 = block.column;
		_row					 = block.row;
		_size					 = block.size;
		_kind					 = block.kind;
		_turns					 = block.turns;
		refresh();
	}

	// Back to placing new objects: the cursor stays where the selected
	// object was.
	void RoomInsideScene::deselect(void)
	{
		_selected.reset();
		_selectedWall.reset();
		keepCursorInside();
		refresh();
	}

	// Remove the selected object, and let what was on it fall.
	void RoomInsideScene::deleteSelected(void)
	{
		if (_selectedWall) {
			auto &items = context().wallItems;
			items.erase(items.begin()
						+ static_cast<std::ptrdiff_t>(*_selectedWall));
			_selectedWall.reset();
			refresh();
			return;
		}
		if (!_selected) {
			_status->setContent("Sélectionnez d'abord un objet");
			return;
		}
		auto &blocks = context().blocks;
		blocks.erase(blocks.begin() + static_cast<std::ptrdiff_t>(*_selected));
		room::settle(blocks);
		_selected.reset();
		refresh();
	}

	room::Block RoomInsideScene::cursorTemplate(void) const
	{
		return room::Block { _column, _row, room::isSizable(_kind) ? _size : 1,
							 0,		  _kind, _turns };
	}

	room::WallItem RoomInsideScene::wallTemplate(void) const
	{
		return room::WallItem { _wallKind, _wall, _wallOffset, _wallBottom };
	}

	// The selected wall item, or the wall cursor when it fits.
	std::optional<room::WallItem> RoomInsideScene::wallCursorItem(void) const
	{
		if (_selectedWall) {
			return context().wallItems[*_selectedWall];
		}
		const room::WallItem item = wallTemplate();
		if (!room::fitsOnWall(context().room, context().wallItems, item)) {
			return std::nullopt;
		}
		return item;
	}

	// Store the cursor block, if it fits under the top of the walls. While
	// an object is selected, "Poser" ends the selection.
	void RoomInsideScene::placeBlock(void)
	{
		if (_selected || _selectedWall) {
			deselect();
			return;
		}
		if (_wallMode) {
			if (const auto item = wallCursorItem()) {
				context().wallItems.push_back(*item);
			}
		} else if (const auto block = cursorBlock()) {
			context().blocks.push_back(*block);
		}
		refresh();
	}

	// The cursor never crosses a wall: a cube is at most as wide as the
	// room, and the first cell leaves room for the footprint. An object
	// larger than the room stays at the first cell, and does not fit.
	void RoomInsideScene::keepCursorInside(void)
	{
		const room::Dimensions dimensions = room::clamp(context().room);
		const int columns				  = room::columnCount(dimensions);
		const int rows					  = room::rowCount(dimensions);

		// A cube or a column is square; a partition runs along the width,
		// or along the length when turned.
		int fits = std::min(columns, rows);
		if (_kind == room::ItemKind::Partition) {
			fits = _turns % 2 == 0 ? columns : rows;
		}
		_size = std::clamp(
			_size, room::kMinBlockCells,
			std::max(room::kMinBlockCells,
					 std::min(room::maxSize(_kind), fits)));
		const room::Block cursor = cursorTemplate();
		_column = std::clamp(_column, 0, std::max(0, columns - cursor.columns()));
		_row	= std::clamp(_row, 0, std::max(0, rows - cursor.rows()));

		// The wall cursor stays on its wall; a door stays on the floor.
		const room::WallItemInfo &info = room::wallItemInfo(_wallKind);
		_wall						   = ((_wall % room::kWallCount)
						  + room::kWallCount)
			% room::kWallCount;
		_wallOffset = std::clamp(
			_wallOffset, 0,
			std::max(0, room::wallLengthCells(dimensions, _wall)
							- info.widthCells));
		_wallBottom = info.onFloor
			? 0
			: std::clamp(_wallBottom, 0,
						 std::max(0, room::wallHeightCells(dimensions)
										 - info.heightCells));
	}

	// Where a block put down at the cursor would rest; while an object is
	// selected, that object.
	std::optional<room::Block> RoomInsideScene::cursorBlock(void) const
	{
		if (_selected) {
			return context().blocks[*_selected];
		}
		return room::landing(context().room, context().blocks,
							 cursorTemplate());
	}

	// The objects, the volume they take and the wall color.
	std::string RoomInsideScene::statusText(void) const
	{
		return room::describeBlocks(context().room, context().blocks);
	}

	// The wall items and the wall color.
	std::string RoomInsideScene::wallsText(void) const
	{
		return room::describeWallItems(context().wallItems) + "   Murs : "
			+ room::wallColorName(context().wallColor)
			+ (context().showGrid ? "" : "   Sans quadrillage");
	}

	// Columns and rows are counted from 1 for people.
	std::string RoomInsideScene::positionText(void) const
	{
		const room::Dimensions dimensions = room::clamp(context().room);

		if (_wallMode) {
			std::string text = room::wallItemInfo(_wallKind).name;
			if (_selectedWall) {
				text = "Élément " + std::to_string(*_selectedWall + 1) + "/"
					+ std::to_string(context().wallItems.size()) + " : "
					+ text;
			}
			text += "  Mur : " + std::string(room::wallName(_wall))
				+ "  Pos. " + std::to_string(_wallOffset + 1) + "/"
				+ std::to_string(room::wallLengthCells(dimensions, _wall))
				+ "  Haut. "
				+ room::formatMetres(_wallBottom * room::kCellCentimetres);
			if (!wallCursorItem()) {
				text += "  ne rentre pas";
			}
			return text;
		}

		const auto cursor = cursorBlock();
		std::string text  = room::itemInfo(_kind).name;
		if (_selected) {
			text = "Objet " + std::to_string(*_selected + 1) + "/"
				+ std::to_string(context().blocks.size()) + " : " + text;
		}
		if (room::isSizable(_kind)) {
			text += " " + std::to_string(_size * room::kCellCentimetres) + " cm";
		}
		text += "  Col. " + std::to_string(_column + 1) + "/"
			+ std::to_string(room::columnCount(dimensions)) + "  Rang "
			+ std::to_string(_row + 1) + "/"
			+ std::to_string(room::rowCount(dimensions)) + "  ";
		if (cursor) {
			text += cursor->bottomCentimetres == 0
				? std::string("au sol")
				: "sur pile " + room::formatMetres(cursor->bottomCentimetres);
		} else {
			text += "ne rentre pas";
		}
		return text;
	}

	// Rewrite the model (the file name changes with its content, so the
	// mesh loads the new one) and the two lines of text.
	void RoomInsideScene::refresh(void)
	{
		const room::Dimensions dimensions = room::clamp(context().room);

		// The selected object or wall item is drawn in green, like the
		// cursor, and the others as usual. Only the cursor of the current
		// mode is shown.
		room::Layout layout = context().placed();
		if (_selected) {
			layout.blocks.erase(layout.blocks.begin()
								+ static_cast<std::ptrdiff_t>(*_selected));
		}
		if (_selectedWall) {
			layout.wallItems.erase(
				layout.wallItems.begin()
				+ static_cast<std::ptrdiff_t>(*_selectedWall));
		}
		if (_wallMode) {
			layout.wallCursor = wallCursorItem();
		} else {
			layout.cursor = cursorBlock();
		}
		const std::string path =
			room::writeModel(dimensions, room::kInsideView, layout);

		_position->setContent(positionText());
		if (path.empty()) {
			_status->setContent("Impossible d'écrire le modèle 3D");
			return;
		}
		_room->setMeshPath(path);
		_status->setContent(statusText());
		_walls->setContent(wallsText());
	}

	// Move the room so the camera stands inside it, at eye height, and put
	// the panel in front of the camera. Runs once, on the first frame.
	void RoomInsideScene::placeAround(const utility::graphic::ViewF &view)
	{
		const room::Dimensions dimensions = room::clamp(context().room);
		const float length = static_cast<float>(dimensions.lengthCentimetres);
		const float height = static_cast<float>(dimensions.heightCentimetres);

		const PoseF camera	= view.getPose();
		const PositionF eye = camera.getPosition();

		// The room faces where the camera looks, level: only the turn
		// around the vertical is kept.
		const auto forward = camera.getOrientation().getForward();
		_yaw			   = std::abs(forward[0]) + std::abs(forward[2]) > 1e-4f
						  ? std::atan2(-forward[0], -forward[2])
						  : 0.0f;

		// Where the viewer stands: centred across, eyes at 1,60 m (lower
		// under a low ceiling), 50 cm in front of the wall behind them.
		const float eyeHeight = std::min(160.0f, height - 20.0f);
		const float behind	  = std::min(50.0f, length / 2.0f);
		const float ahead	  = length / 2.0f - behind;
		_centreX			  = eye.x - std::sin(_yaw) * ahead;
		_centreY			  = eye.y + height / 2.0f - eyeHeight;
		_centreZ			  = eye.z - std::cos(_yaw) * ahead;

		placeRoom();
		placePanel(view);
	}

	// Turning the viewer by `angle` is the same as turning the room by
	// -angle around them. The camera itself never turns: the panel then
	// always faces it with the orientation guillaume lays out correctly.
	void RoomInsideScene::turnRoom(const PositionF &eye, float angle)
	{
		const float turn = -angle;
		const float dx	 = _centreX - eye.x;
		const float dz	 = _centreZ - eye.z;
		_centreX		 = eye.x + dx * std::cos(turn) + dz * std::sin(turn);
		_centreZ		 = eye.z - dx * std::sin(turn) + dz * std::cos(turn);
		_yaw += turn;
		placeRoom();
	}

	// guillaume draws a mesh centred on (pose + width/2, pose - height/2),
	// pushed toward the viewer by half its depth + 1 along its forward
	// axis, and turned with the pose: find the pose that puts the centre
	// of the room at (_centreX, _centreY, _centreZ).
	void RoomInsideScene::placeRoom(void)
	{
		const room::Dimensions dimensions = room::clamp(context().room);
		// Width and depth include the walls on both sides.
		const float walls = 2.0f * room::kWallThicknessCentimetres;
		const float width =
			static_cast<float>(dimensions.widthCentimetres) + walls;
		const float length =
			static_cast<float>(dimensions.lengthCentimetres) + walls;
		const float height = static_cast<float>(dimensions.heightCentimetres);

		// The forward axis of a turn of _yaw around the vertical.
		const float forwardX = -std::sin(_yaw);
		const float forwardZ = -std::cos(_yaw);
		const float push	 = length / 2.0f + 1.0f;

		auto &transform =
			getComponentRegistry().getComponent<components::Transform>(
				_room->getIdentifier());
		PoseF pose = transform.getPose();
		pose.setPosition(PositionF(_centreX - width / 2.0f + forwardX * push,
								   _centreY + height / 2.0f,
								   _centreZ + forwardZ * push));
		pose.setOrientation(utility::graphic::OrientationF(
			0.0f, std::sin(_yaw / 2.0f), 0.0f, std::cos(_yaw / 2.0f)));
		transform.setPose(pose);
	}

	// In front of the camera, its bottom just under eye level, before the
	// far wall when the room is short. The panel is never turned: guillaume
	// (the pinned revision) lays out the children of a view along the world
	// axes, so a turned panel would leave its texts and buttons behind.
	void RoomInsideScene::placePanel(const utility::graphic::ViewF &view)
	{
		const room::Dimensions dimensions = room::clamp(context().room);

		const PoseF camera	= view.getPose();
		const PositionF eye = camera.getPosition();

		// Straight ahead of the viewer, level.
		const auto forward = camera.getOrientation().getForward();
		float aheadX	   = forward[0];
		float aheadZ	   = forward[2];
		const float level  = std::sqrt(aheadX * aheadX + aheadZ * aheadZ);
		if (level > 1e-4f) {
			aheadX /= level;
			aheadZ /= level;
		} else {
			aheadX = 0.0f;
			aheadZ = -1.0f;
		}

		// Its position is its top-left corner; it faces -Z, its width along
		// X and its height along Y.
		const auto &bound =
			getComponentRegistry().getComponent<components::Bound>(
				_panel->getIdentifier());
		// 2,50 m away, or closer (down to 1,80 m) when a wall would hide its
		// middle part:
		// the centre and the points half-way to its sides must stay 20 cm
		// inside the walls. The room is turned by _yaw: check in its axes.
		const float halfWidth  = dimensions.widthCentimetres / 2.0f - 20.0f;
		const float halfLength = dimensions.lengthCentimetres / 2.0f - 20.0f;
		const auto inside	   = [&](float worldX, float worldZ) {
			 const float x = (worldX - _centreX) * std::cos(_yaw)
				 - (worldZ - _centreZ) * std::sin(_yaw);
			 const float z = (worldX - _centreX) * std::sin(_yaw)
				 + (worldZ - _centreZ) * std::cos(_yaw);
			 return std::abs(x) < halfWidth && std::abs(z) < halfLength;
		};
		// The panel's own right is +X (it is never turned).
		const float side = bound.getWidth() / 4.0f;
		float distance	 = 250.0f;
		// Not closer than 1,80 m, so it stays on screen: facing a near
		// wall, the wall may then hide a part of it.
		while (distance > 180.0f) {
			const float x = eye.x + aheadX * distance;
			const float z = eye.z + aheadZ * distance;
			if (inside(x, z) && inside(x - side, z) && inside(x + side, z)) {
				break;
			}
			distance -= 5.0f;
		}
		const PositionF corner(
			eye.x + aheadX * distance - bound.getWidth() / 2.0f,
			eye.y + bound.getHeight() * 0.9f, eye.z + aheadZ * distance);
		_panel->setPose(
			PoseF(corner, utility::graphic::OrientationF(0.0f, 0.0f, 0.0f, 1.0f)));
	}

}	 // namespace app::scenes
