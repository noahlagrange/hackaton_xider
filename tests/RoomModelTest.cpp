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

/**
 * @file
 * @brief Tests of the room model and of the blocks (src/room/RoomModel.*,
 * src/room/Blocks.*), without a window.
 */

#include <cstddef>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <algorithm>
#include <cmath>

#include "room/Blocks.hpp"
#include "room/Layout.hpp"
#include "room/WallItems.hpp"
#include "room/RoomModel.hpp"

namespace
{
	int failures = 0;

	/**
	 * @brief Record a failed expectation without stopping the test.
	 * @param condition What must hold.
	 * @param message What to print when it does not.
	 */
	void expect(bool condition, std::string_view message)
	{
		if (!condition) {
			std::cerr << "FAILED: " << message << std::endl;
			++failures;
		}
	}

	/**
	 * @brief Count the lines of an OBJ text that start with a keyword.
	 * @param obj The OBJ text.
	 * @param keyword "v", "vt" or "f".
	 * @return The number of lines.
	 */
	std::size_t countLines(const std::string &obj, std::string_view keyword)
	{
		std::istringstream lines(obj);
		std::string line;
		std::size_t count = 0;

		while (std::getline(lines, line)) {
			if (line.rfind(std::string(keyword) + " ", 0) == 0) {
				++count;
			}
		}
		return count;
	}
}	 // namespace

int main(void)
{
	using namespace app::room;

	// Cells along a side: a partial cell counts as one.
	expect(cellsAlong(400) == 16, "4 m is 16 cells of 25 cm");
	expect(cellsAlong(410) == 17, "4,10 m needs a partial 17th cell");
	expect(cellsAlong(25) == 1, "25 cm is one cell");

	expect(formatMetres(425) == "4,25 m", "formatMetres(425)");
	expect(formatMetres(1005) == "10,05 m", "formatMetres(1005)");
	expect(describe({ 400, 500, 250 })
			   == "Sol : 20,00 m²   Volume : 50,00 m³   Quadrillage 25 cm : "
				  "16 x 20 carreaux",
		   "describe: area, volume and grid");

	// Limits.
	const Dimensions tooBig = clamp({ 99999, 1, 99999 });
	expect(tooBig.widthCentimetres == kMaxSideCentimetres, "width clamped");
	expect(tooBig.lengthCentimetres == kMinSideCentimetres, "length clamped");
	expect(tooBig.heightCentimetres == kMaxHeightCentimetres,
		   "height clamped");

	// A 4 m x 5 m x 2,5 m room: 16 x 20 floor cells, and two walls drawn
	// (the two facing the viewer are cut away).
	const Dimensions room { 400, 500, 250 };
	for (int view = 0; view < kViewCount; ++view) {
		ModelStats stats;
		const std::string obj = buildObj(room, view, &stats);

		expect(stats.floorCells == 16 * 20, "16 x 20 floor cells");
		expect(stats.wallsDrawn == 2, "two walls kept in every view");

		// The two walls kept are one along the width (16 x 10 cells) and one
		// along the length (20 x 10 cells).
		expect(stats.wallCells == 16 * 10 + 20 * 10,
			   "one width wall and one length wall");

		const std::size_t cells = stats.floorCells + stats.wallCells
			+ stats.wallEdgeCells + stats.blockCells;
		expect(countLines(obj, "v") == cells * 4, "four corners per cell");
		expect(countLines(obj, "vt") == cells * 4,
			   "one texture coordinate per corner");
		expect(countLines(obj, "f") == cells * 2, "two triangles per cell");
	}

	// Views turn the model: view 0 and view 1 differ, view 4 is view 0.
	expect(buildObj(room, 0) != buildObj(room, 1), "views differ");
	expect(buildObj(room, 0) == buildObj(room, 4),
		   "the view wraps after four turns");

	// Inside view: no cut-away, the four walls.
	{
		ModelStats stats;
		buildObj(room, kInsideView, &stats);
		expect(stats.wallsDrawn == 4, "inside: four walls");
		expect(stats.wallCells == 2 * (16 * 10) + 2 * (20 * 10),
			   "inside: two width walls and two length walls");
	}

	// Blocks: only whole cells hold a block.
	expect(columnCount({ 410, 500, 250 }) == 16, "4,10 m holds 16 columns");
	expect(rowCount({ 410, 500, 250 }) == 20, "5 m holds 20 rows");

	// Blocks land on the floor, or on the highest block under them.
	{
		std::vector<Block> blocks;
		const auto first = landing(room, blocks, 0, 0, 2);
		expect(first && first->bottomCentimetres == 0, "first block on floor");
		blocks.push_back(*first);

		const auto onTop = landing(room, blocks, 1, 1, 1);
		expect(onTop && onTop->bottomCentimetres == 50,
			   "a block over a 50 cm block lands at 50 cm");
		const auto beside = landing(room, blocks, 2, 0, 1);
		expect(beside && beside->bottomCentimetres == 0,
			   "a block next to it lands on the floor");

		expect(!landing(room, blocks, 15, 0, 2), "no block across a wall");
		expect(!landing(room, blocks, -1, 0, 1), "no block outside the room");

		// The pile stops at the top of the walls.
		const Dimensions low { 400, 500, 100 };
		std::vector<Block> pile;
		for (int level = 0; level < 4; ++level) {
			const auto block = landing(low, pile, 0, 0, 1);
			expect(block.has_value(), "four 25 cm blocks fit under 1 m");
			if (block) {
				pile.push_back(*block);
			}
		}
		expect(!landing(low, pile, 0, 0, 1), "a fifth one is too high");

		// Six faces of size x size cells per block, cursor included.
		ModelStats stats;
		const Block cursor { 4, 4, 3, 0 };
		const std::string obj =
			buildObj(room, kInsideView,
					 Layout { .blocks = blocks, .cursor = cursor }, &stats);
		expect(stats.blockCells == 6 * 4 + 6 * 9, "block and cursor faces");
		expect(countLines(obj, "f")
				   == (stats.floorCells + stats.wallCells + stats.wallEdgeCells
					+ stats.blockCells)
					   * 2,
			   "two triangles per cell, blocks included");
		expect(obj != buildObj(room, kInsideView), "blocks change the model");

		expect(describeBlocks(room, blocks)
				   == "1 objet   Volume occupé : 0,12 m³ (0,25 %)",
			   "describeBlocks: count, volume and share");
	}

	// Furniture: footprint, turns, stacking and drawing.
	{
		const Block sofa { 0, 0, 1, 0, ItemKind::Sofa, 0 };
		expect(sofa.columns() == 8 && sofa.rows() == 4, "sofa: 2 m x 1 m");
		Block turned = sofa;
		turned.turns = 1;
		expect(turned.columns() == 4 && turned.rows() == 8,
			   "a quarter turn swaps the footprint");

		std::vector<Block> placed;
		const auto chair =
			landing(room, placed, Block { 2, 2, 1, 0, ItemKind::Chair, 0 });
		expect(chair && chair->bottomCentimetres == 0, "chair on the floor");
		placed.push_back(*chair);
		const auto onChair =
			landing(room, placed, Block { 3, 3, 1, 0, ItemKind::Cube, 0 });
		expect(onChair && onChair->bottomCentimetres == 90,
			   "a cube on the chair lands at 90 cm");

		// A 2 m sofa does not fit across a 1,50 m room, turned it does.
		const Dimensions narrow { 150, 500, 250 };
		expect(!landing(narrow, {}, sofa), "sofa too wide for the room");
		expect(landing(narrow, {}, turned).has_value(), "turned sofa fits");

		// Every kind draws something, cursor included, and turning changes
		// the model.
		for (int index = 1; index < kItemKindCount; ++index) {
			const Block item { 0, 0, 1, 0, static_cast<ItemKind>(index), 0 };
			ModelStats stats;
			const std::string obj =
				buildObj(room, kInsideView,
						 Layout { .blocks = { item }, .cursor = item }, &stats);
			expect(stats.blockCells > 0, "furniture is drawn");
			expect(countLines(obj, "f")
					   == (stats.floorCells + stats.wallCells
						   + stats.wallEdgeCells + stats.blockCells)
						   * 2,
				   "two triangles per quad");
			// The flower pot and a column are the same seen from every
			// side.
			Block quarter = item;
			quarter.turns = 1;
			expect(item.kind == ItemKind::FlowerPot
					   || item.kind == ItemKind::Column
					   || buildObj(room, kInsideView, Layout { .blocks = { item } })
						   != buildObj(room, kInsideView,
									   Layout { .blocks = { quarter } }),
				   "turning a chair or a sofa changes the model");
		}
		expect(describeBlocks(room, { sofa })
				   == "1 objet   Volume occupé : 1,70 m³ (3,40 %)",
			   "sofa volume: 2 x 1 x 0,85 m");
	}

	// Settling: what was on an object falls when it goes.
	{
		std::vector<Block> pile { { 0, 0, 2, 0, ItemKind::Cube, 0 },
								  { 0, 0, 1, 50, ItemKind::Cube, 0 },
								  { 5, 5, 1, 0, ItemKind::Cube, 0 } };
		pile.erase(pile.begin());
		settle(pile);
		expect(pile[0].bottomCentimetres == 0, "the top cube falls");
		expect(pile[1].bottomCentimetres == 0, "the other cube stays");
		expect(pile[0].column == 0 && pile[1].column == 5,
			   "settle keeps the order");
	}

	// Wall colors: each one changes the walls, and only the walls.
	{
		ModelStats plain;
		const std::string cream = buildObj(room, kInsideView, Layout {}, &plain);
		for (int color = 1; color < kWallColorCount; ++color) {
			ModelStats painted;
			const std::string obj =
				buildObj(room, kInsideView, Layout { .wallColor = color },
						 &painted);
			expect(obj != cream, "a wall color changes the model");
			expect(painted.wallCells == plain.wallCells
					   && countLines(obj, "v") == countLines(cream, "v"),
				   "a wall color keeps the geometry");
		}
		expect(std::string(wallColorName(3)) == "Bleu", "color names");
		expect(buildObj(room, kInsideView,
						Layout { .wallColor = kWallColorCount })
				   == cream,
			   "the wall color wraps");
	}

	// Partitions and columns: full height, on a free floor, nothing on top.
	{
		std::vector<Block> placed;
		const auto partition = landing(
			room, placed, Block { 0, 4, 8, 0, ItemKind::Partition, 0 });
		expect(partition && partition->columns() == 8
				   && partition->rows() == 1,
			   "a 2 m partition along the width");
		expect(partition->heightCentimetres() == room.heightCentimetres,
			   "a partition goes up to the ceiling");
		placed.push_back(*partition);
		expect(!landing(room, placed, Block { 2, 4, 1, 0, ItemKind::Cube, 0 }),
			   "nothing on a partition");
		expect(landing(room, placed, Block { 3, 0, 1, 0, ItemKind::Column, 0 })
				   .has_value(),
			   "a column beside the partition fits");
		expect(!landing(room, placed,
						Block { 3, 3, 2, 0, ItemKind::Column, 0 }),
			   "a column across the partition does not");
		Block turned = *partition;
		turned.turns = 1;
		expect(turned.columns() == 1 && turned.rows() == 8,
			   "a turned partition goes along the length");

		ModelStats stats;
		const std::string obj = buildObj(
			room, kInsideView, Layout { .blocks = placed }, &stats);
		// 2 m x 2,50 m x 10 cm: 8 x 10 cells on each side, 8 on the top
		// and bottom, 10 on each end.
		expect(stats.blockCells == 2 * 80 + 2 * 8 + 2 * 10,
			   "a partition is cut into cells");
		expect(countLines(obj, "f")
				   == (stats.floorCells + stats.wallCells + stats.wallEdgeCells
					+ stats.blockCells)
					   * 2,
			   "two triangles per quad, partition included");
	}

	// Doors, windows and shelves on the walls.
	{
		// room is 400 x 500 x 250: 16 x 20 x 10 cells.
		std::vector<WallItem> items;
		const WallItem door { WallKind::Door, 0, 2, 0 };
		expect(fitsOnWall(room, items, door), "a door on the far wall");
		expect(!fitsOnWall(room, items, WallItem { WallKind::Door, 0, 2, 1 }),
			   "a door stands on the floor");
		expect(!fitsOnWall(room, items, WallItem { WallKind::Door, 0, 14, 0 }),
			   "a door does not cross a corner");
		items.push_back(door);
		expect(!fitsOnWall(room, items,
						   WallItem { WallKind::Window, 0, 4, 4 }),
			   "a window does not overlap the door");
		expect(fitsOnWall(room, items, WallItem { WallKind::Window, 0, 6, 4 }),
			   "a window beside the door");
		expect(fitsOnWall(room, items, WallItem { WallKind::Window, 1, 16, 4 }),
			   "the side walls are 20 cells long");
		expect(!fitsOnWall(room, items,
						   WallItem { WallKind::Shelf, 0, 0, 10 }),
			   "a shelf under the ceiling");
		expect(fitsOnWall(room, items, door, 0), "an item ignores itself");
		items.push_back(WallItem { WallKind::Window, 1, 8, 4 });
		items.push_back(WallItem { WallKind::Shelf, 2, 0, 6 });

		ModelStats plain;
		buildObj(room, kInsideView, Layout {}, &plain);
		ModelStats stats;
		const std::string obj = buildObj(
			room, kInsideView, Layout { .wallItems = items }, &stats);
		expect(stats.wallCells == plain.wallCells - 3 * 8 - 4 * 4,
			   "doors and windows cut holes in the walls");
		expect(stats.wallEdgeCells == plain.wallEdgeCells - 3 * 8 - 4 * 4,
			   "and through them: the outer faces have the same holes");
		expect(stats.wallItemQuads == 6 * (6 + 6 + 3),
			   "every part of the items is drawn");
		expect(countLines(obj, "f")
				   == (stats.floorCells + stats.wallCells
					   + stats.wallEdgeCells + stats.wallItemQuads)
					   * 2,
			   "two triangles per quad, wall items included");
		expect(describeWallItems(items) == "1 porte, 1 fenêtre, 1 étagère",
			   "describeWallItems");

		// Seen from outside, items on hidden walls are left out.
		ModelStats outside;
		buildObj(room, 0, Layout { .wallItems = items }, &outside);
		expect(outside.wallItemQuads < stats.wallItemQuads,
			   "items on hidden walls are not drawn");
	}

	// Walls are 10 cm thick, outside the room: the model is 20 cm wider
	// and longer, whatever is placed. Without the grid, the geometry stays
	// and every corner uses the middle of its tile.
	{
		const std::string obj = buildObj(room, kInsideView, Layout {});
		double minX = 1e9, maxX = -1e9, minZ = 1e9, maxZ = -1e9;
		std::istringstream lines(obj);
		std::string line;
		while (std::getline(lines, line)) {
			if (line.rfind("v ", 0) == 0) {
				std::istringstream values(line.substr(2));
				double vx = 0, vy = 0, vz = 0;
				values >> vx >> vy >> vz;
				minX = std::min(minX, vx);
				maxX = std::max(maxX, vx);
				minZ = std::min(minZ, vz);
				maxZ = std::max(maxZ, vz);
			}
		}
		expect(std::abs(maxX - minX - 4.2) < 1e-6
				   && std::abs(maxZ - minZ - 5.2) < 1e-6,
			   "the walls add 10 cm on every side");

		const std::vector<WallItem> door { { WallKind::Door, 0, 2, 0 } };
		const std::string withDoor =
			buildObj(room, kInsideView, Layout { .wallItems = door });
		expect(withDoor.find("v ") != std::string::npos, "door model");

		Layout plainLayout;
		plainLayout.grid = false;
		ModelStats gridStats;
		ModelStats plainStats;
		const std::string gridded =
			buildObj(room, kInsideView, Layout {}, &gridStats);
		const std::string plain =
			buildObj(room, kInsideView, plainLayout, &plainStats);
		expect(plain != gridded, "without the grid the model changes");
		expect(countLines(plain, "v") == countLines(gridded, "v")
				   && plainStats.wallCells == gridStats.wallCells,
			   "without the grid the geometry stays");
	}

	if (failures == 0) {
		std::cout << "room model: all checks passed" << std::endl;
		return 0;
	}
	return 1;
}
