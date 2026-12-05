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

#include "room/RoomModel.hpp"

/**
 * @file
 * @brief Objects stored in a room: cubes, furniture (chair, sofa, flower
 * pot), partitions and columns, placed on the 25 cm grid. Cubes and
 * furniture can be stacked; all can be turned.
 *
 * Partitions and columns go from the floor to the top of the walls: they
 * need a free footprint, and nothing can go on them.
 *
 * An object covers whole grid cells: its footprint. Placed at a column and
 * a row, it falls onto the highest object under its footprint (or the
 * floor), like a box put down on a pile. Objects never leave the room: they
 * stay inside the walls and under the height of the walls.
 *
 * Plain C++: no engine and no widget, so it is tested without a window.
 */

namespace app::room
{
	/// Smallest and largest side of a cube, in grid cells.
	inline constexpr int kMinBlockCells = 1;
	inline constexpr int kMaxBlockCells = 4;

	/// The kinds of objects that can be placed.
	enum class ItemKind { Cube, Chair, Sofa, FlowerPot, Partition, Column };

	/// Number of kinds of objects.
	inline constexpr int kItemKindCount = 6;

	/**
	 * @brief Whether a kind of object has a size that can change: the side
	 * of a cube or a column, the length of a partition.
	 * @param kind The kind.
	 * @return True for cubes, partitions and columns.
	 */
	bool isSizable(ItemKind kind);

	/**
	 * @brief The largest size of a kind of object, in cells.
	 * @param kind The kind.
	 * @return 4 for a cube (1 m), 16 for a partition (4 m), 2 for a column
	 * (50 cm), 1 for furniture.
	 */
	int maxSize(ItemKind kind);

	/**
	 * @brief Whether a kind of object goes from the floor to the top of
	 * the walls.
	 * @param kind The kind.
	 * @return True for partitions and columns.
	 */
	bool isFullHeight(ItemKind kind);

	/**
	 * @brief What a kind of object looks like from outside: its name, its
	 * icon and its size before it is turned.
	 */
	struct ItemInfo {
		const char *name;			///< Shown to people, in French
		const char *icon;			///< Material Symbols name
		int columns;				///< Cells along the width
		int rows;					///< Cells along the length
		int heightCentimetres;		///< Height; a cube's is its side, and
									///< 0 for the full height of the room
	};

	/**
	 * @brief The description of a kind of object.
	 * @param kind The kind.
	 * @return Its name, icon and size. A cube's size is for a side of one
	 * cell.
	 */
	const ItemInfo &itemInfo(ItemKind kind);

	/**
	 * @brief An object placed in the room.
	 *
	 * Columns go from the left wall to the right wall, rows from the far
	 * wall (in front of the viewer inside the room) toward the viewer. A
	 * piece of furniture faces the viewer when it is not turned.
	 */
	struct Block {
		int column = 0;	   ///< First cell along the width, from the left
		int row	   = 0;	   ///< First cell along the length, from the far wall
		int size   = 1;	   ///< Side of a cube or column, length of a
						   ///< partition, in cells. Furniture: 1
		int bottomCentimetres = 0;	  ///< Height of its bottom above the floor
		ItemKind kind		  = ItemKind::Cube;	   ///< What it is
		int turns = 0;	  ///< Quarter turns clockwise seen from above, 0-3
		int fullHeightCentimetres = 0;	  ///< Partitions and columns: the
										  ///< height of the room

		/// Equal when every field is.
		bool operator==(const Block &) const = default;

		/**
		 * @brief The cells it covers along the width, once turned.
		 * @return The number of columns.
		 */
		int columns(void) const;

		/**
		 * @brief The cells it covers along the length, once turned.
		 * @return The number of rows.
		 */
		int rows(void) const;

		/**
		 * @brief Its height.
		 * @return The height, in centimetres.
		 */
		int heightCentimetres(void) const;

		/**
		 * @brief The side of a cube, in centimetres.
		 * @return size x 25 cm.
		 */
		int sideCentimetres(void) const
		{
			return size * kCellCentimetres;
		}

		/**
		 * @brief The height of its top above the floor.
		 * @return bottom + height, in centimetres.
		 */
		int topCentimetres(void) const
		{
			return bottomCentimetres + heightCentimetres();
		}
	};

	/**
	 * @brief Whole grid cells along the width: a partial cell at the end
	 * cannot hold an object.
	 * @param dimensions The room.
	 * @return The number of columns.
	 */
	int columnCount(const Dimensions &dimensions);

	/**
	 * @brief Whole grid cells along the length.
	 * @param dimensions The room.
	 * @return The number of rows.
	 */
	int rowCount(const Dimensions &dimensions);

	/**
	 * @brief The height of the pile under a rectangle of cells: the top of
	 * the highest object that covers one of them, or 0 for the floor.
	 * @param blocks The objects already placed.
	 * @param column, row The first cell of the rectangle.
	 * @param columns, rows Its size, in cells.
	 * @return The height, in centimetres.
	 */
	int stackHeight(const std::vector<Block> &blocks, int column, int row,
					int columns, int rows);

	/**
	 * @brief Where an object put down would land.
	 * @param dimensions The room.
	 * @param blocks The objects already placed.
	 * @param wanted The object, its kind, size, turns, column and row set;
	 * its bottom is ignored.
	 * @return The object, resting on the pile under it, or nothing when it
	 * would cross a wall or rise above the walls. A partition or a column
	 * needs a free footprint and gets the height of the room.
	 */
	std::optional<Block> landing(const Dimensions &dimensions,
								 const std::vector<Block> &blocks,
								 Block wanted);

	/**
	 * @brief Where a cube put down would land (see the other landing()).
	 * @param dimensions The room.
	 * @param blocks The objects already placed.
	 * @param column, row The first cell of the cube.
	 * @param size The side of the cube, in cells.
	 * @return The cube, or nothing when it does not fit.
	 */
	std::optional<Block> landing(const Dimensions &dimensions,
								 const std::vector<Block> &blocks, int column,
								 int row, int size);

	/**
	 * @brief Let every object fall onto what is under it, after an object
	 * was moved or removed: those that were on it come down.
	 *
	 * The objects fall in order of height, lowest first; their order in
	 * the vector is kept.
	 * @param blocks The objects, updated.
	 */
	void settle(std::vector<Block> &blocks);

	/**
	 * @brief The volume the objects take up: footprint x height of each.
	 * @param blocks The objects.
	 * @return The volume, in cubic centimetres.
	 */
	long long occupiedCubicCentimetres(const std::vector<Block> &blocks);

	/**
	 * @brief Number of objects, volume taken and share of the room, in one
	 * line: "3 objets   Volume occupé : 0,19 m³ (0,4 %)".
	 * @param dimensions The room.
	 * @param blocks The objects.
	 * @return The text.
	 */
	std::string describeBlocks(const Dimensions &dimensions,
							   const std::vector<Block> &blocks);

}	 // namespace app::room
