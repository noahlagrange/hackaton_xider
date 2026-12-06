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

#include <optional>
#include <string>
#include <vector>

#include "room/Blocks.hpp"
#include "room/RoomModel.hpp"
#include "room/WallItems.hpp"

/**
 * @file
 * @brief Everything placed in a room, and the model of the room with it.
 */

namespace app::room
{
	/**
	 * @brief What is placed in a room, and what is about to be.
	 */
	struct Layout {
		std::vector<Block> blocks {};	 ///< Objects on the floor or piled
		std::vector<WallItem> wallItems {};	   ///< Doors, windows, shelves
		std::optional<Block> cursor {};	   ///< Object about to be placed
		std::optional<WallItem> wallCursor {};	  ///< Wall item about to be
											   ///< placed
		int wallColor = 0;	  ///< 0 to kWallColorCount - 1
		bool grid	  = true;	 ///< False: plain surfaces, no 25 cm grid
	};

	/**
	 * @brief Build the OBJ text of a room with what is placed in it. The
	 * cursors are drawn in green; doors and windows cut the walls.
	 * @param dimensions The room.
	 * @param view The view direction, or kInsideView.
	 * @param layout What is placed.
	 * @param stats Filled with what the model contains, when not null.
	 * @return The OBJ file content.
	 */
	std::string buildObj(const Dimensions &dimensions, int view,
						 const Layout &layout, ModelStats *stats = nullptr);

	/**
	 * @brief Write the model of a room with what is placed in it (see
	 * writeModel(const Dimensions &, int)).
	 * @param dimensions The room.
	 * @param view The view direction, or kInsideView.
	 * @param layout What is placed.
	 * @return The path to give to the Mesh widget, or an empty string when
	 * the file could not be written.
	 */
	std::string writeModel(const Dimensions &dimensions, int view,
						   const Layout &layout);

	/**
	 * @brief An empty room with walls of a color.
	 * @param wallColor 0 to kWallColorCount - 1.
	 * @return A layout with nothing placed.
	 */
	inline Layout paintedWalls(int wallColor)
	{
		Layout layout;
		layout.wallColor = wallColor;
		return layout;
	}

}	 // namespace app::room
