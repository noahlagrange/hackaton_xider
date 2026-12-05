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

#include "room/WallItems.hpp"

namespace app::room
{
	const WallItemInfo &wallItemInfo(WallKind kind)
	{
		// A 75 x 200 cm door, a 100 x 100 cm window with its sill at 1 m,
		// a 1 m shelf at 1,50 m.
		static const WallItemInfo kItems[kWallKindCount] = {
			{ "Porte", "door_front", 3, 8, 0, true, true },
			{ "Fenêtre", "window", 4, 4, 4, true, false },
			{ "Étagère", "shelves", 4, 1, 6, false, false },
		};
		return kItems[static_cast<int>(kind)];
	}

	const char *wallName(int wall)
	{
		static const char *const kNames[kWallCount] = { "fond", "droite",
														"devant", "gauche" };
		return kNames[((wall % kWallCount) + kWallCount) % kWallCount];
	}

	int wallLengthCells(const Dimensions &requested, int wall)
	{
		const Dimensions dimensions = clamp(requested);
		const int centimetres		= wall % 2 == 0
				  ? dimensions.widthCentimetres
				  : dimensions.lengthCentimetres;
		return centimetres / kCellCentimetres;
	}

	int wallHeightCells(const Dimensions &dimensions)
	{
		return clamp(dimensions).heightCentimetres / kCellCentimetres;
	}

	bool fitsOnWall(const Dimensions &dimensions,
					const std::vector<WallItem> &items, const WallItem &item,
					std::optional<std::size_t> ignored)
	{
		const WallItemInfo &info = item.info();

		if (item.wall < 0 || item.wall >= kWallCount || item.offset < 0
			|| item.bottom < 0 || (info.onFloor && item.bottom != 0)
			|| item.offset + info.widthCells
				> wallLengthCells(dimensions, item.wall)
			|| item.bottom + info.heightCells > wallHeightCells(dimensions)) {
			return false;
		}

		for (std::size_t index = 0; index < items.size(); ++index) {
			const WallItem &other = items[index];
			if (index == ignored || other.wall != item.wall) {
				continue;
			}
			// Two rectangles overlap when they overlap along both axes.
			const bool along = other.offset < item.offset + info.widthCells
				&& item.offset < other.offset + other.info().widthCells;
			const bool up = other.bottom < item.bottom + info.heightCells
				&& item.bottom < other.bottom + other.info().heightCells;
			if (along && up) {
				return false;
			}
		}
		return true;
	}

	std::string describeWallItems(const std::vector<WallItem> &items)
	{
		int counts[kWallKindCount] = {};
		for (const WallItem &item: items) {
			++counts[static_cast<int>(item.kind)];
		}

		const auto count = [](int number, const char *one, const char *many) {
			return std::to_string(number) + " " + (number > 1 ? many : one);
		};
		return count(counts[0], "porte", "portes") + ", "
			+ count(counts[1], "fenêtre", "fenêtres") + ", "
			+ count(counts[2], "étagère", "étagères");
	}

}	 // namespace app::room
