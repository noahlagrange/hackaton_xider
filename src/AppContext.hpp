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

#include <functional>
#include <string>
#include <vector>

#include <utility/graphic/view.hpp>

#include "room/Blocks.hpp"
#include "room/Layout.hpp"
#include "room/WallItems.hpp"
#include "room/RoomModel.hpp"
#include "scripting/Services.hpp"

/**
 * @file
 * @brief State shared between the host loop and the scenes.
 *
 * guillaume creates the scenes itself, so a scene cannot receive constructor
 * arguments from the host. Both sides reach the shared state through context()
 * instead.
 */

namespace app
{
	/**
	 * @brief What the host loop and the scenes exchange.
	 */
	struct Context {
		/// Settings, per-frame values and requests. Exposed to the Python
		/// scripts on platforms where scripting is enabled.
		scripting::Services scripting;

		/// Set by the active scene: shows a line of text in the window. Empty
		/// when no scene displays the status.
		std::function<void(const std::string &)> showStatus;

		/// The status currently shown, so it is only pushed when it changes.
		/// A scene clears it when it sets showStatus.
		std::string shownStatus;

		/// The room chosen in RoomSetupScene and shown by RoomScene.
		room::Dimensions room;

		/// The blocks placed in the room by RoomInsideScene. Emptied when
		/// the room gets other dimensions.
		std::vector<room::Block> blocks;

		/// The doors, windows and shelves placed on the walls by
		/// RoomInsideScene. Emptied when the room gets other dimensions.
		std::vector<room::WallItem> wallItems;

		/// The color of the walls, 0 to room::kWallColorCount - 1 (see
		/// room::wallColorName()).
		int wallColor = 0;

		/// False when the viewer hid the 25 cm grid (RoomInsideScene).
		bool showGrid = true;

		/// True while RoomInsideScene is active: the desktop host then moves
		/// the camera with the room keys (A/E turn, Ctrl/Shift go up and
		/// down, I calls the panel).
		bool roomControls = false;

		/// The viewer's turn since the last frame, in radians, positive to
		/// the left (A/E keys, mouse), added by the desktop host;
		/// RoomInsideScene turns the room the other way and clears this.
		float roomTurn = 0.0f;

		/// Set by the host when the viewer asks for the panel (I key);
		/// RoomInsideScene puts it in front of the view and clears this.
		bool panelRequested = false;

		/// The view direction of RoomScene, 0 to room::kViewCount - 1.
		int roomView = 0;

		/**
		 * @brief What is placed in the room, without cursor.
		 * @return The blocks, the wall items and the wall color.
		 */
		room::Layout placed(void) const
		{
			room::Layout layout;
			layout.blocks	 = blocks;
			layout.wallItems = wallItems;
			layout.wallColor = wallColor;
			layout.grid		 = showGrid;
			return layout;
		}

		/// Set by the active scene when it needs the camera: the host calls
		/// it once per frame, before the guillaume frame, with the engine's
		/// view. Empty when no scene needs it.
		std::function<void(const utility::graphic::ViewF &)> onFrame;
	};

	/**
	 * @brief Get the application context.
	 *
	 * The context lives until the program exits, so it outlives the script
	 * runtime and the scenes.
	 * @return The context.
	 */
	Context &context(void);

}	 // namespace app
