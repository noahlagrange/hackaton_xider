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

#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include <guillaume/scene.hpp>

#include <guillaume/entities/mesh.hpp>
#include <guillaume/entities/text.hpp>
#include <guillaume/entities/view.hpp>

#include <utility/graphic/view.hpp>

#include "room/Blocks.hpp"
#include "room/WallItems.hpp"

/**
 * @file
 * @brief The scene where the viewer stands inside the room they created and
 * places cubes and furniture in it, on the 25 cm grid.
 */

namespace app::scenes
{
	/**
	 * @brief Inside the room of context().room, at real scale (1 unit =
	 * 1 cm), with a panel to place blocks.
	 *
	 * The panel chooses an object (cube, chair, sofa, flower pot, partition,
	 * column) or a wall item (door, window, shelf). A green
	 * cursor shows where it lands: the panel moves it along the width and
	 * the length, one grid cell at a time, turns it, and changes the size of
	 * a cube (25 cm to 1 m). "Poser" stores the object there, on top of the
	 * pile under it. The objects are kept in context().blocks.
	 *
	 * A wall item puts the panel in wall mode: the arrows move the cursor
	 * along the chosen wall and up and down it, another button goes to the
	 * next wall. Doors and windows cut a hole in their wall. The items are
	 * kept in context().wallItems.
	 *
	 * The panel also selects an object already placed (previous, next):
	 * it turns green, and the arrows, the turn and the size buttons then
	 * change it instead of the cursor; it can be deleted. Objects that were
	 * on it fall when it moves or goes.
	 *
	 * guillaume places the room in front of the camera like any widget; on
	 * the first frame, placeAround() moves it around the camera so the
	 * viewer stands inside, at eye height. On desktop the host then moves
	 * the camera with the room keys (context().roomControls): A/E turn
	 * (the room turns around the viewer, see turnRoom()),
	 * Ctrl/Shift go up and down, I brings the panel in front of the view.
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

		/**
		 * @brief Put the panel in front of the camera: on entering, and
		 * when the viewer presses I (context().panelRequested).
		 * @param view The engine's view (the camera).
		 */
		void placePanel(const utility::graphic::ViewF &view);

		/**
		 * @brief Turn the room around the viewer, as if they had turned the
		 * other way (see context().roomTurn).
		 * @param eye The camera position.
		 * @param angle The viewer's turn, in radians, positive to the left.
		 */
		void turnRoom(const utility::graphic::PositionF &eye, float angle);

		/**
		 * @brief Move the room mesh so its centre is at the stored centre,
		 * turned by the stored angle.
		 */
		void placeRoom(void);

		/**
		 * @brief Build the panel: position, buttons and counts.
		 */
		void makePanel(void);

		/**
		 * @brief Move the cursor by whole cells, staying inside the room.
		 * @param columns Cells toward the right wall (negative: left).
		 * @param rows Cells toward the viewer (negative: far wall).
		 */
		void moveCursor(int columns, int rows);

		/**
		 * @brief Make the cursor cube bigger or smaller by one cell (cubes
		 * only: furniture keeps its size).
		 * @param cells +1 or -1.
		 */
		void resizeCursor(int cells);

		/**
		 * @brief Choose what the next object is.
		 * @param kind A cube, a chair, a sofa or a flower pot.
		 */
		void chooseKind(room::ItemKind kind);

		/**
		 * @brief Choose a door, a window or a shelf: the panel goes to
		 * wall mode.
		 * @param kind The wall item.
		 */
		void chooseWallKind(room::WallKind kind);

		/**
		 * @brief Put the wall cursor (or the selected wall item) on the
		 * next wall, clockwise.
		 */
		void nextWall(void);

		/**
		 * @brief Turn the cursor object a quarter turn clockwise.
		 */
		void turnCursor(void);

		/**
		 * @brief The wall cursor: kind, wall, offset and bottom.
		 * @return The wall item.
		 */
		room::WallItem wallTemplate(void) const;

		/**
		 * @brief The wall item shown in green: the selected one, or the
		 * wall cursor when it fits.
		 * @return The item, or nothing when the cursor does not fit.
		 */
		std::optional<room::WallItem> wallCursorItem(void) const;

		/**
		 * @brief Put the selected wall item where the wall cursor says.
		 * @return False, and nothing changed, when it does not fit there.
		 */
		bool moveSelectedWallItem(void);

		/**
		 * @brief Remove the last object, or the last wall item in wall
		 * mode.
		 */
		void undo(void);

		/**
		 * @brief The cursor object, before it lands: kind, size, turns,
		 * column and row.
		 * @return The object, its bottom at 0.
		 */
		room::Block cursorTemplate(void) const;

		/**
		 * @brief Store a block where the cursor lands, if it fits. While an
		 * object is selected, end the selection instead.
		 */
		void placeBlock(void);

		/**
		 * @brief Select the previous or the next object placed, in the
		 * order they were placed.
		 * @param step -1 or +1.
		 */
		void select(int step);

		/**
		 * @brief End the selection: the panel places new objects again.
		 */
		void deselect(void);

		/**
		 * @brief Remove the selected object; those on it fall.
		 */
		void deleteSelected(void);

		/**
		 * @brief Apply a change of the cursor state (column, row, size,
		 * turns): to the selected object if there is one, which then lands
		 * again, or to the cursor. A change that would make the selected
		 * object leave the room is undone.
		 * @param change Changes the cursor state.
		 */
		void edit(const std::function<void(void)> &change);

		/**
		 * @brief Put the selected object where the cursor state says: lift
		 * it, let the others fall, then put it down there.
		 * @return False, and nothing changed, when it does not fit there.
		 */
		bool moveSelected(void);

		/**
		 * @brief Keep the cursor size and position inside the room.
		 */
		void keepCursorInside(void);

		/**
		 * @brief Where the cursor block would land now.
		 * @return The block, or nothing when it does not fit.
		 */
		std::optional<room::Block> cursorBlock(void) const;

		/**
		 * @brief The line that tells where the cursor is.
		 * @return "Chaise  Col. 3/16  Rang 1/20  au sol", after "Objet 2/5 :"
		 * when an object is selected.
		 */
		std::string positionText(void) const;

		/**
		 * @brief The line under the buttons.
		 * @return "3 objets   Volume occupé : ...".
		 */
		std::string statusText(void) const;

		/**
		 * @brief The last line of the panel.
		 * @return "1 porte, 2 fenêtres, 0 étagère   Murs : Bleu".
		 */
		std::string wallsText(void) const;

		/**
		 * @brief Show the texts and regenerate the model with the blocks
		 * and the cursor.
		 */
		void refresh(void);

		bool _placed = false;	 ///< True once placeAround() has run
		float _centreX = 0.0f;	  ///< Centre of the room, in the world
		float _centreY = 0.0f;	  ///< Centre of the room, in the world
		float _centreZ = 0.0f;	  ///< Centre of the room, in the world
		float _yaw	   = 0.0f;	  ///< Turn of the room around the vertical
		int _column	 = 0;		 ///< Cursor: first cell from the left wall
		int _row	 = 0;		 ///< Cursor: first cell from the far wall
		int _size	 = 2;		 ///< Cursor: side of a cube, in cells
		int _turns	 = 0;		 ///< Cursor: quarter turns
		room::ItemKind _kind = room::ItemKind::Cube;	///< Cursor: kind
		std::optional<std::size_t>
			_selected;	  ///< Index of the selected object in context().blocks
		bool _wallMode = false;	   ///< True while placing wall items
		room::WallKind _wallKind = room::WallKind::Door;	///< Wall cursor
		int _wall		= 0;	///< Wall cursor: wall, as in room::WallItem
		int _wallOffset = 0;	///< Wall cursor: first cell along the wall
		int _wallBottom = 0;	///< Wall cursor: first cell up the wall
		std::optional<std::size_t>
			_selectedWall;	  ///< Index of the selected item in
							  ///< context().wallItems
		std::shared_ptr<guillaume::entities::Mesh> _room;	 ///< The room
		std::shared_ptr<guillaume::entities::View> _panel;	 ///< Panel
		std::shared_ptr<guillaume::entities::Text>
			_position;	  ///< Where the cursor is
		std::shared_ptr<guillaume::entities::Text>
			_status;	///< Number of blocks and volume taken
		std::shared_ptr<guillaume::entities::Text>
			_walls;	   ///< Wall items and wall color
	};

}	 // namespace app::scenes
