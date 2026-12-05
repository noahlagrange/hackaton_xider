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

#include "room/Blocks.hpp"

#include <algorithm>

namespace app::room
{
	const ItemInfo &itemInfo(ItemKind kind)
	{
		// Sizes of common furniture, rounded to whole grid cells.
		static const ItemInfo kItems[kItemKindCount] = {
			{ "Cube", "deployed_code", 1, 1, kCellCentimetres },
			{ "Chaise", "chair_alt", 2, 2, 90 },
			{ "Canapé", "weekend", 8, 4, 85 },
			{ "Pot de fleur", "potted_plant", 2, 2, 100 },
			{ "Cloison", "border_vertical", 1, 1, 0 },
			{ "Colonne", "view_week", 1, 1, 0 },
		};
		return kItems[static_cast<int>(kind)];
	}

	bool isSizable(ItemKind kind)
	{
		return kind == ItemKind::Cube || kind == ItemKind::Partition
			|| kind == ItemKind::Column;
	}

	int maxSize(ItemKind kind)
	{
		switch (kind) {
			case ItemKind::Cube:
				return kMaxBlockCells;
			case ItemKind::Partition:
				return 16;
			case ItemKind::Column:
				return 2;
			default:
				return 1;
		}
	}

	bool isFullHeight(ItemKind kind)
	{
		return kind == ItemKind::Partition || kind == ItemKind::Column;
	}

	int Block::columns(void) const
	{
		if (kind == ItemKind::Cube || kind == ItemKind::Column) {
			return size;
		}
		if (kind == ItemKind::Partition) {
			// One cell thick, `size` cells long, along the width unturned.
			return turns % 2 == 0 ? size : 1;
		}
		const ItemInfo &info = itemInfo(kind);
		return turns % 2 == 0 ? info.columns : info.rows;
	}

	int Block::rows(void) const
	{
		if (kind == ItemKind::Cube || kind == ItemKind::Column) {
			return size;
		}
		if (kind == ItemKind::Partition) {
			return turns % 2 == 0 ? 1 : size;
		}
		const ItemInfo &info = itemInfo(kind);
		return turns % 2 == 0 ? info.rows : info.columns;
	}

	int Block::heightCentimetres(void) const
	{
		if (kind == ItemKind::Cube) {
			return sideCentimetres();
		}
		if (isFullHeight(kind)) {
			return fullHeightCentimetres;
		}
		return itemInfo(kind).heightCentimetres;
	}

	int columnCount(const Dimensions &dimensions)
	{
		return clamp(dimensions).widthCentimetres / kCellCentimetres;
	}

	int rowCount(const Dimensions &dimensions)
	{
		return clamp(dimensions).lengthCentimetres / kCellCentimetres;
	}

	int stackHeight(const std::vector<Block> &blocks, int column, int row,
					int columns, int rows)
	{
		int height = 0;

		for (const Block &block: blocks) {
			// Two rectangles overlap when they overlap along both axes.
			const bool acrossColumns = block.column < column + columns
				&& column < block.column + block.columns();
			const bool acrossRows =
				block.row < row + rows && row < block.row + block.rows();
			if (acrossColumns && acrossRows) {
				height = std::max(height, block.topCentimetres());
			}
		}
		return height;
	}

	std::optional<Block> landing(const Dimensions &requested,
								 const std::vector<Block> &blocks,
								 Block wanted)
	{
		const Dimensions dimensions = clamp(requested);

		if (wanted.size < 1 || wanted.size > maxSize(wanted.kind)) {
			return std::nullopt;
		}
		if (wanted.column < 0 || wanted.row < 0
			|| wanted.column + wanted.columns() > columnCount(dimensions)
			|| wanted.row + wanted.rows() > rowCount(dimensions)) {
			return std::nullopt;
		}

		wanted.bottomCentimetres = stackHeight(
			blocks, wanted.column, wanted.row, wanted.columns(), wanted.rows());

		// A partition or a column stands on the floor, up to the top of the
		// walls.
		if (isFullHeight(wanted.kind)) {
			if (wanted.bottomCentimetres != 0) {
				return std::nullopt;
			}
			wanted.fullHeightCentimetres = dimensions.heightCentimetres;
		}
		if (wanted.topCentimetres() > dimensions.heightCentimetres) {
			return std::nullopt;
		}
		return wanted;
	}

	std::optional<Block> landing(const Dimensions &dimensions,
								 const std::vector<Block> &blocks, int column,
								 int row, int size)
	{
		return landing(dimensions, blocks,
					   Block { column, row, size, 0, ItemKind::Cube, 0, 0 });
	}

	void settle(std::vector<Block> &blocks)
	{
		// Lowest first, so each object falls onto objects already settled.
		std::vector<std::size_t> order(blocks.size());
		for (std::size_t index = 0; index < order.size(); ++index) {
			order[index] = index;
		}
		std::stable_sort(order.begin(), order.end(),
						 [&blocks](std::size_t a, std::size_t b) {
							 return blocks[a].bottomCentimetres
								 < blocks[b].bottomCentimetres;
						 });

		std::vector<Block> settled;
		for (const std::size_t index: order) {
			Block &block			= blocks[index];
			block.bottomCentimetres = stackHeight(
				settled, block.column, block.row, block.columns(), block.rows());
			settled.push_back(block);
		}
	}

	long long occupiedCubicCentimetres(const std::vector<Block> &blocks)
	{
		long long volume = 0;

		for (const Block &block: blocks) {
			volume += 1LL * block.columns() * kCellCentimetres * block.rows()
				* kCellCentimetres * block.heightCentimetres();
		}
		return volume;
	}

	std::string describeBlocks(const Dimensions &requested,
							   const std::vector<Block> &blocks)
	{
		const Dimensions dimensions = clamp(requested);
		const long long occupied	= occupiedCubicCentimetres(blocks);
		const long long room		= 1LL * dimensions.widthCentimetres
			* dimensions.lengthCentimetres * dimensions.heightCentimetres;

		// In hundredths: 1 m³ = 1 000 000 cm³; a share of 100 % = 10 000.
		return std::to_string(blocks.size())
			+ (blocks.size() > 1 ? " objets" : " objet")
			+ "   Volume occupé : " + formatHundredths(occupied / 10000)
			+ " m³ (" + formatHundredths(occupied * 10000 / room) + " %)";
	}

}	 // namespace app::room
