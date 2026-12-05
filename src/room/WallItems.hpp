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
#include <optional>
#include <string>
#include <vector>

#include "room/RoomModel.hpp"

/**
 * @file
 * @brief Doors, windows and shelves on the walls of a room, placed on the
 * 25 cm grid of the walls.
 *
 * A wall item covers whole cells of one wall: along the wall from its
 * start, and up from the floor. Doors and windows cut a hole in the wall;
 * a shelf sticks out of it. Two items of the same wall cannot overlap.
 *
 * Plain C++: no engine and no widget, so it is tested without a window.
 */

namespace app::room
{
	/// The kinds of wall items.
	enum class WallKind { Door, Window, Shelf };

	/// Number of kinds of wall items.
	inline constexpr int kWallKindCount = 3;

	/// Number of walls: 0 far, 1 right, 2 near, 3 left, seen from inside
	/// the room facing the far wall.
	inline constexpr int kWallCount = 4;

	/**
	 * @brief What a kind of wall item looks like from outside.
	 */
	struct WallItemInfo {
		const char *name;	   ///< Shown to people, in French
		const char *icon;	   ///< Material Symbols name
		int widthCells;		   ///< Cells along the wall
		int heightCells;	   ///< Cells up the wall
		int bottomCells;	   ///< Height of its bottom when first placed
		bool hole;			   ///< True when it cuts a hole in the wall
		bool onFloor;		   ///< True when its bottom stays at the floor
	};

	/**
	 * @brief The description of a kind of wall item.
	 * @param kind The kind.
	 * @return Its name, icon, size and placement.
	 */
	const WallItemInfo &wallItemInfo(WallKind kind);

	/**
	 * @brief A door, a window or a shelf on a wall.
	 *
	 * Along the far and near walls, cells go from the left wall to the
	 * right wall; along the left and right walls, from the far wall toward
	 * the viewer.
	 */
	struct WallItem {
		WallKind kind = WallKind::Door;	   ///< What it is
		int wall	  = 0;				   ///< 0 far, 1 right, 2 near, 3 left
		int offset	  = 0;	  ///< First cell along the wall
		int bottom	  = 0;	  ///< First cell up the wall, from the floor

		/// Equal when every field is.
		bool operator==(const WallItem &) const = default;

		/**
		 * @brief Its description.
		 * @return wallItemInfo(kind).
		 */
		const WallItemInfo &info(void) const
		{
			return wallItemInfo(kind);
		}
	};

	/**
	 * @brief The name of a wall, for people.
	 * @param wall 0 to kWallCount - 1.
	 * @return "fond", "droite", "devant" or "gauche".
	 */
	const char *wallName(int wall);

	/**
	 * @brief Whole grid cells along a wall.
	 * @param dimensions The room.
	 * @param wall 0 to kWallCount - 1.
	 * @return The number of cells.
	 */
	int wallLengthCells(const Dimensions &dimensions, int wall);

	/**
	 * @brief Whole grid cells up the walls.
	 * @param dimensions The room.
	 * @return The number of cells.
	 */
	int wallHeightCells(const Dimensions &dimensions);

	/**
	 * @brief Whether a wall item can go where it says: on its wall, inside
	 * it, and over no other item of that wall.
	 * @param dimensions The room.
	 * @param items The items already placed.
	 * @param item The item.
	 * @param ignored An index of `items` to leave out (the item being moved),
	 * or nothing.
	 * @return True when it fits.
	 */
	bool fitsOnWall(const Dimensions &dimensions,
					const std::vector<WallItem> &items, const WallItem &item,
					std::optional<std::size_t> ignored = std::nullopt);

	/**
	 * @brief Number of doors, windows and shelves, in one line: "1 porte,
	 * 2 fenêtres, 0 étagère".
	 * @param items The items.
	 * @return The text.
	 */
	std::string describeWallItems(const std::vector<WallItem> &items);

}	 // namespace app::room
