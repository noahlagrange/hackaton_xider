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

#include "room/RoomModel.hpp"

#include "room/Layout.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <numbers>
#include <sstream>
#include <utility>

namespace app::room
{
	namespace
	{
		/// A point or a direction, in metres.
		struct Vec3 {
			double x = 0.0;	   ///< Left to right
			double y = 0.0;	   ///< Bottom to top
			double z = 0.0;	   ///< Back (negative) to front (positive)
		};

		/// The sum of two points or directions, axis by axis.
		Vec3 operator+(Vec3 a, Vec3 b)
		{
			return { a.x + b.x, a.y + b.y, a.z + b.z };
		}

		/// A point or a direction scaled by a factor.
		Vec3 operator*(Vec3 a, double factor)
		{
			return { a.x * factor, a.y * factor, a.z * factor };
		}

		/// Tiles of assets/textures/room_grid.png, left to right, and the
		/// pixels of one tile.
		constexpr int kFloorTile  = 0;
		constexpr int kWallXTile  = 1;	  ///< Left and right walls
		constexpr int kWallZTile  = 2;	  ///< Back and front walls
		constexpr int kBlockTile  = 3;	  ///< Blocks placed in the room
		constexpr int kCursorTile = 4;	  ///< The block about to be placed
		constexpr int kWoodTile	  = 5;	  ///< Furniture: frames and legs
		constexpr int kFabricTile = 6;	  ///< Furniture: seats and cushions
		constexpr int kPotTile	  = 7;	  ///< Furniture: terracotta pot
		constexpr int kLeafTile	  = 8;	  ///< Furniture: plant
		constexpr int kFirstWallColorTile = 9;	  ///< Then 2 per other color
		constexpr int kGlassTile		  = 19;	   ///< Window panes
		constexpr int kTileCount		  = 20;

		/// The wall color, wrapped into 0 to kWallColorCount - 1.
		int wrapWallColor(int wallColor)
		{
			return ((wallColor % kWallColorCount) + kWallColorCount)
				% kWallColorCount;
		}

		/**
		 * @brief The texture tile of a wall: two shades per color, one for
		 * the walls facing X, one for the walls facing Z, so neighbouring
		 * walls stay apart without shading.
		 * @param wallColor The color.
		 * @param facingX True for the left and right walls.
		 * @return The tile.
		 */
		int wallTile(int wallColor, bool facingX)
		{
			const int color = wrapWallColor(wallColor);
			if (color == 0) {
				return facingX ? kWallXTile : kWallZTile;
			}
			return kFirstWallColorTile + 2 * (color - 1) + (facingX ? 0 : 1);
		}
		constexpr int kTilePixels = 64;

		/**
		 * @brief Turn a point toward the viewer: a yaw around Y (-35° for
		 * view 0, then 90° more per view), then a 30° tilt around X.
		 *
		 * The viewer looks toward -Z, so the tilt lowers the front of the
		 * room and shows the floor from above. kInsideView keeps the point
		 * as it is.
		 * @param v The point, in metres.
		 * @param view The view direction.
		 * @return The turned point.
		 */
		Vec3 rotate(Vec3 v, int view)
		{
			if (view == kInsideView) {
				// The inside view is a 30° tilt around X, but no yaw.
				return v;
			}

			const double degree = std::numbers::pi / 180.0;
			const double yaw	= (-35.0 + 90.0 * view) * degree;
			const double pitch	= 30.0 * degree;

			const double x = v.x * std::cos(yaw) + v.z * std::sin(yaw);
			const double z = -v.x * std::sin(yaw) + v.z * std::cos(yaw);

			// The depth is flattened: guillaume moves a model toward the
			// viewer by half its depth, which makes a deep preview look too
			// big and off-centre. Seen from the front, a flat model looks
			// the same, and the order of the surfaces is kept.
			constexpr double kFlatten = 0.05;
			return { x, v.y * std::cos(pitch) - z * std::sin(pitch),
					 (v.y * std::sin(pitch) + z * std::cos(pitch)) * kFlatten };
		}

		/// False while buildObj() writes a model without the 25 cm grid:
		/// writeSurface() then gives every corner the middle of its tile,
		/// which is the plain fill color. The model is built on one thread.
		bool gGrid = true;

		/// A texture coordinate inside a tile, half a pixel away from its
		/// edges so filtering does not pick up the next tile.
		double inset(double fraction)
		{
			const double margin = 0.5 / kTilePixels;
			return margin + fraction * (1.0 - 2.0 * margin);
		}

		/**
		 * @brief Write a rectangle cut into 25 cm cells: per cell, four
		 * corners, their texture coordinates and two triangles.
		 *
		 * A partial cell (at the end of a side that is not a multiple of
		 * 25 cm) covers the same part of its tile, so the grid keeps its
		 * spacing.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param origin A corner of the rectangle, in metres.
		 * @param alongU, alongV Unit directions of its sides.
		 * @param lengthU, lengthV Lengths of its sides, in centimetres.
		 * @param tile The texture tile of its cells.
		 * @param skip Tells, from the cell's position along U and V in
		 * cells, whether to leave it out (a hole for a door or a window).
		 * Empty to keep every cell.
		 * @return The number of cells written.
		 */
		std::size_t writeSurface(std::ostringstream &out, std::size_t &corners,
								 int view, Vec3 origin, Vec3 alongU,
								 int lengthU, Vec3 alongV, int lengthV,
								 int tile,
								 const std::function<bool(int, int)> &skip = {})
		{
			std::size_t cells = 0;

			for (int u0 = 0; u0 < lengthU; u0 += kCellCentimetres) {
				const int u1 = std::min(u0 + kCellCentimetres, lengthU);
				for (int v0 = 0; v0 < lengthV; v0 += kCellCentimetres) {
					const int v1 = std::min(v0 + kCellCentimetres, lengthV);
					if (skip
						&& skip(u0 / kCellCentimetres, v0 / kCellCentimetres)) {
						continue;
					}

					const std::pair<int, int> cell[] = {
						{ u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 }
					};
					for (const auto &[u, v]: cell) {
						const Vec3 p = rotate(origin + alongU * (u / 100.0)
												  + alongV * (v / 100.0),
											  view);
						const double fu = gGrid
							? double(u - u0) / kCellCentimetres
							: 0.5;
						const double fv = gGrid
							? double(v - v0) / kCellCentimetres
							: 0.5;
						out << "v " << p.x << ' ' << p.y << ' ' << p.z
							<< "\nvt " << (tile + inset(fu)) / kTileCount
							<< ' ' << inset(fv) << '\n';
					}

					// OBJ indices start at 1; a corner's vertex and texture
					// coordinate share the same index.
					const std::size_t a = corners + 1;
					out << "f " << a << '/' << a << ' ' << a + 1 << '/'
						<< a + 1 << ' ' << a + 2 << '/' << a + 2 << '\n'
						<< "f " << a << '/' << a << ' ' << a + 2 << '/'
						<< a + 2 << ' ' << a + 3 << '/' << a + 3 << '\n';
					corners += 4;
					++cells;
				}
			}
			return cells;
		}

		/// The view, wrapped into 0 to kViewCount - 1; kInsideView is kept.
		int wrapView(int view)
		{
			if (view == kInsideView) {
				return view;
			}
			return ((view % kViewCount) + kViewCount) % kViewCount;
		}

		/**
		 * @brief Write the six faces of a block, each cut into 25 cm cells.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param floorCorner The corner of the floor at the left wall and
		 * the far wall, in metres.
		 * @param block The block.
		 * @param tile The texture tile of its cells.
		 * @return The number of cells written.
		 */
		std::size_t writeBlock(std::ostringstream &out, std::size_t &corners,
							   int view, Vec3 floorCorner, const Block &block,
							   int tile)
		{
			const Vec3 x { 1.0, 0.0, 0.0 };
			const Vec3 y { 0.0, 1.0, 0.0 };
			const Vec3 z { 0.0, 0.0, 1.0 };
			const int side	   = block.sideCentimetres();
			const double metre = side / 100.0;

			// The corner of the block nearest the left and far walls, at its
			// bottom.
			const Vec3 low = floorCorner
				+ x * (block.column * kCellCentimetres / 100.0)
				+ y * (block.bottomCentimetres / 100.0)
				+ z * (block.row * kCellCentimetres / 100.0);

			std::size_t cells = 0;
			// Bottom and top, far and near sides, left and right sides.
			cells += writeSurface(out, corners, view, low, x, side, z, side, tile);
			cells += writeSurface(out, corners, view, low + y * metre, x, side,
								  z, side, tile);
			cells += writeSurface(out, corners, view, low, x, side, y, side, tile);
			cells += writeSurface(out, corners, view, low + z * metre, x, side,
								  y, side, tile);
			cells += writeSurface(out, corners, view, low, z, side, y, side, tile);
			cells += writeSurface(out, corners, view, low + x * metre, z, side,
								  y, side, tile);
			return cells;
		}

		/**
		 * @brief Write one rectangle as a single quad that shows a whole
		 * texture tile (no grid cut), for furniture.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param origin A corner, in metres.
		 * @param u, v The two sides, in metres, from that corner.
		 * @param tile The texture tile.
		 * @return 1, the number of quads written.
		 */
		std::size_t writeQuad(std::ostringstream &out, std::size_t &corners,
							  int view, Vec3 origin, Vec3 u, Vec3 v, int tile)
		{
			const Vec3 points[] = { origin, origin + u, origin + u + v,
									origin + v };
			const std::pair<double, double> texture[] = {
				{ 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }
			};
			for (int corner = 0; corner < 4; ++corner) {
				const Vec3 p = rotate(points[corner], view);
				out << "v " << p.x << ' ' << p.y << ' ' << p.z << "\nvt "
					<< (tile + inset(texture[corner].first)) / kTileCount << ' '
					<< inset(texture[corner].second) << '\n';
			}
			const std::size_t a = corners + 1;
			out << "f " << a << '/' << a << ' ' << a + 1 << '/' << a + 1 << ' '
				<< a + 2 << '/' << a + 2 << '\n'
				<< "f " << a << '/' << a << ' ' << a + 2 << '/' << a + 2 << ' '
				<< a + 3 << '/' << a + 3 << '\n';
			corners += 4;
			return 1;
		}

		/// A box of a piece of furniture, in centimetres, in the frame of
		/// the object before it is turned: x across its width, y up, z from
		/// its back to its front.
		struct Part {
			double x0, y0, z0;	  ///< Lowest corner
			double x1, y1, z1;	  ///< Highest corner
			int tile;			  ///< Texture tile
		};

		/**
		 * @brief The boxes a piece of furniture is made of. Its back is at
		 * z = 0: unturned, it faces the viewer inside the room.
		 * @param kind The kind of furniture (not a cube).
		 * @return The boxes, in centimetres.
		 */
		std::vector<Part> partsOf(ItemKind kind)
		{
			switch (kind) {
				case ItemKind::Chair:	 // 50 x 50 cm, seat at 45 cm
					return {
						{ 3, 0, 3, 7, 45, 7, kWoodTile },		  // legs
						{ 43, 0, 3, 47, 45, 7, kWoodTile },
						{ 3, 0, 43, 7, 45, 47, kWoodTile },
						{ 43, 0, 43, 47, 45, 47, kWoodTile },
						{ 0, 45, 0, 50, 50, 50, kFabricTile },	  // seat
						{ 3, 50, 0, 47, 90, 5, kWoodTile },		  // back
					};
				case ItemKind::Sofa:	// 200 x 100 cm, seat at 45 cm
					return {
						{ 5, 0, 5, 15, 10, 15, kWoodTile },		  // feet
						{ 185, 0, 5, 195, 10, 15, kWoodTile },
						{ 5, 0, 85, 15, 10, 95, kWoodTile },
						{ 185, 0, 85, 195, 10, 95, kWoodTile },
						{ 0, 10, 0, 200, 35, 100, kFabricTile },	  // base
						{ 0, 35, 0, 200, 85, 22, kFabricTile },	  // back
						{ 0, 35, 22, 18, 60, 100, kFabricTile },	  // arms
						{ 182, 35, 22, 200, 60, 100, kFabricTile },
						{ 18, 35, 22, 99, 45, 100, kFabricTile },	  // cushions
						{ 101, 35, 22, 182, 45, 100, kFabricTile },
					};
				case ItemKind::FlowerPot:	 // 50 x 50 cm, 1 m high
					return {
						{ 12, 0, 12, 38, 32, 38, kPotTile },	  // pot
						{ 9, 32, 9, 41, 38, 41, kPotTile },		  // rim
						{ 22, 38, 22, 28, 50, 28, kLeafTile },	  // stem
						{ 4, 50, 4, 46, 82, 46, kLeafTile },	  // leaves
						{ 12, 82, 12, 38, 100, 38, kLeafTile },
					};
				case ItemKind::Cube:	// drawn by writeBlock
				case ItemKind::Partition:	 // drawn by writeStructure
				case ItemKind::Column:
					break;
			}
			return {};
		}

		/**
		 * @brief Turn a point of an object by quarter turns, clockwise seen
		 * from above, keeping it inside the turned footprint.
		 * @param x, z The point, in centimetres, in the unturned object.
		 * @param width, depth The unturned footprint, in centimetres.
		 * @param turns The quarter turns, 0 to 3.
		 * @return The point in the turned object.
		 */
		std::pair<double, double> turnPoint(double x, double z, double width,
											double depth, int turns)
		{
			for (int turn = 0; turn < turns; ++turn) {
				const double turned = depth - z;
				z					= x;
				x					= turned;
				std::swap(width, depth);
			}
			return { x, z };
		}

		/**
		 * @brief Write a piece of furniture, box by box.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param floorCorner The corner of the floor at the left wall and
		 * the far wall, in metres.
		 * @param item The object (not a cube).
		 * @param cursor True to draw it all in the cursor color.
		 * @return The number of quads written.
		 */
		std::size_t writeFurniture(std::ostringstream &out,
								   std::size_t &corners, int view,
								   Vec3 floorCorner, const Block &item,
								   bool cursor)
		{
			const Vec3 x { 1.0, 0.0, 0.0 };
			const Vec3 y { 0.0, 1.0, 0.0 };
			const Vec3 z { 0.0, 0.0, 1.0 };
			const ItemInfo &info = itemInfo(item.kind);
			const double width	 = info.columns * kCellCentimetres;
			const double depth	 = info.rows * kCellCentimetres;

			// The corner of the footprint nearest the left and far walls.
			const Vec3 base = floorCorner
				+ x * (item.column * kCellCentimetres / 100.0)
				+ y * (item.bottomCentimetres / 100.0)
				+ z * (item.row * kCellCentimetres / 100.0);

			std::size_t quads = 0;
			for (const Part &part: partsOf(item.kind)) {
				// Turning a box by quarter turns gives a box: turn two
				// opposite corners and keep the lowest and highest values.
				const auto [ax, az] =
					turnPoint(part.x0, part.z0, width, depth, item.turns);
				const auto [bx, bz] =
					turnPoint(part.x1, part.z1, width, depth, item.turns);
				const Vec3 low = base + x * (std::min(ax, bx) / 100.0)
					+ y * (part.y0 / 100.0) + z * (std::min(az, bz) / 100.0);
				const Vec3 sizeX = x * (std::abs(bx - ax) / 100.0);
				const Vec3 sizeY = y * ((part.y1 - part.y0) / 100.0);
				const Vec3 sizeZ = z * (std::abs(bz - az) / 100.0);
				const int tile	 = cursor ? kCursorTile : part.tile;

				// Bottom, top, back, front, left, right.
				quads += writeQuad(out, corners, view, low, sizeX, sizeZ, tile);
				quads += writeQuad(out, corners, view, low + sizeY, sizeX,
								   sizeZ, tile);
				quads += writeQuad(out, corners, view, low, sizeX, sizeY, tile);
				quads += writeQuad(out, corners, view, low + sizeZ, sizeX,
								   sizeY, tile);
				quads += writeQuad(out, corners, view, low, sizeZ, sizeY, tile);
				quads += writeQuad(out, corners, view, low + sizeX, sizeZ,
								   sizeY, tile);
			}
			return quads;
		}

		/**
		 * @brief Write a box given by a corner and its three edges: six
		 * quads, each showing a whole tile.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param corner A corner, in metres.
		 * @param a, b, c The three edges from that corner, in metres.
		 * @param tile The texture tile.
		 * @return 6, the number of quads written.
		 */
		std::size_t writeBox(std::ostringstream &out, std::size_t &corners,
							 int view, Vec3 corner, Vec3 a, Vec3 b, Vec3 c,
							 int tile)
		{
			writeQuad(out, corners, view, corner, a, b, tile);
			writeQuad(out, corners, view, corner + c, a, b, tile);
			writeQuad(out, corners, view, corner, a, c, tile);
			writeQuad(out, corners, view, corner + b, a, c, tile);
			writeQuad(out, corners, view, corner, b, c, tile);
			writeQuad(out, corners, view, corner + a, b, c, tile);
			return 6;
		}

		/**
		 * @brief Write a partition (10 cm thick, in the middle of its row
		 * of cells) or a column (2,5 cm inside its cells), from the floor
		 * to the top of the walls, in the wall color.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param floorCorner The corner of the floor at the left wall and
		 * the far wall, in metres.
		 * @param item The partition or column.
		 * @param cursor True to draw it in the cursor color.
		 * @param wallColor The wall color.
		 * @param roomHeight The height of the walls, in centimetres: the
		 * room may have been made higher or lower since it was placed.
		 * @return The number of quads written.
		 */
		std::size_t writeStructure(std::ostringstream &out,
								   std::size_t &corners, int view,
								   Vec3 floorCorner, const Block &item,
								   bool cursor, int wallColor, int roomHeight)
		{
			const Vec3 x { 1.0, 0.0, 0.0 };
			const Vec3 y { 0.0, 1.0, 0.0 };
			const Vec3 z { 0.0, 0.0, 1.0 };
			const double cell = kCellCentimetres;

			// In centimetres, from the corner of the floor.
			double x0 = item.column * cell;
			double z0 = item.row * cell;
			double x1 = x0 + item.columns() * cell;
			double z1 = z0 + item.rows() * cell;
			if (item.kind == ItemKind::Partition) {
				// Along the width unturned, along the length turned.
				if (item.turns % 2 == 0) {
					z0 += 7.5;
					z1 -= 7.5;
				} else {
					x0 += 7.5;
					x1 -= 7.5;
				}
			} else {
				x0 += 2.5;
				z0 += 2.5;
				x1 -= 2.5;
				z1 -= 2.5;
			}

			const int tile = cursor
				? kCursorTile
				: wallTile(wallColor, item.kind != ItemKind::Partition
										  || item.turns % 2 != 0);
			// Six faces cut into 25 cm cells, like the walls.
			const Vec3 corner =
				floorCorner + x * (x0 / 100.0) + z * (z0 / 100.0);
			const int across = static_cast<int>(x1 - x0);	 // whole cm
			const int deep	 = static_cast<int>(z1 - z0);
			std::size_t cells = 0;
			for (const Vec3 &start: { corner, corner + z * (deep / 100.0) }) {
				cells += writeSurface(out, corners, view, start, x, across, y,
									  roomHeight, tile);
			}
			for (const Vec3 &start: { corner, corner + x * (across / 100.0) }) {
				cells += writeSurface(out, corners, view, start, z, deep, y,
									  roomHeight, tile);
			}
			for (const Vec3 &start:
				 { corner, corner + y * (roomHeight / 100.0) }) {
				cells += writeSurface(out, corners, view, start, x, across, z,
									  deep, tile);
			}
			return cells;
		}

		/// A box of a wall item, in centimetres, in the frame of the item:
		/// u along the wall from its first cell, v up from its bottom cell,
		/// d from the wall into the room.
		struct WallPart {
			double u0, v0, d0;	  ///< Lowest corner
			double u1, v1, d1;	  ///< Highest corner
			int tile;			  ///< Texture tile
		};

		/**
		 * @brief The boxes a wall item is made of.
		 * @param kind The kind.
		 * @return The boxes, in centimetres.
		 */
		std::vector<WallPart> wallPartsOf(WallKind kind)
		{
			switch (kind) {
				// Doors and windows sit in their hole, through the wall:
				// their frame goes from the outer face (d = -10) to a little
				// inside the room, and lines the sides of the hole.
				case WallKind::Door:	// 75 x 200 cm
					return {
						{ 0, 0, -10, 5, 200, 2, kWoodTile },	  // jambs
						{ 70, 0, -10, 75, 200, 2, kWoodTile },
						{ 5, 195, -10, 70, 200, 2, kWoodTile },	  // lintel
						{ 5, 0, -7, 70, 195, -3, kWoodTile },	  // leaf
						{ 58, 95, -3, 63, 102, 2, kPotTile },	  // handle
						{ 58, 95, -10, 63, 102, -7, kPotTile },	  // outside
					};
				case WallKind::Window:	  // 100 x 100 cm
					return {
						{ 0, 0, -10, 100, 6, 6, kWoodTile },	  // sill
						{ 0, 94, -10, 100, 100, 1, kWoodTile },	  // head
						{ 0, 6, -10, 6, 94, 1, kWoodTile },		  // sides
						{ 94, 6, -10, 100, 94, 1, kWoodTile },
						{ 48, 6, -6, 52, 94, -2, kWoodTile },	  // mullion
						{ 6, 6, -4.5, 94, 94, -3.5, kGlassTile },	 // glass
					};
				case WallKind::Shelf:	 // 100 cm, in a 25 cm band
					return {
						{ 0, 12, 0, 100, 15, 25, kWoodTile },	  // plank
						{ 8, 0, 0, 11, 12, 18, kWoodTile },		  // brackets
						{ 89, 0, 0, 92, 12, 18, kWoodTile },
					};
			}
			return {};
		}

		/**
		 * @brief Write a door, a window or a shelf on its wall.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param origin The bottom corner where the wall starts, in metres.
		 * @param along The unit direction along the wall.
		 * @param inward The unit direction from the wall into the room.
		 * @param item The item.
		 * @param cursor True to draw it in the cursor color.
		 * @return The number of quads written.
		 */
		std::size_t writeWallItem(std::ostringstream &out, std::size_t &corners,
								  int view, Vec3 origin, Vec3 along,
								  Vec3 inward, const WallItem &item,
								  bool cursor)
		{
			const Vec3 up { 0.0, 1.0, 0.0 };
			const Vec3 start = origin
				+ along * (item.offset * kCellCentimetres / 100.0)
				+ up * (item.bottom * kCellCentimetres / 100.0);

			std::size_t quads = 0;
			for (const WallPart &part: wallPartsOf(item.kind)) {
				quads += writeBox(
					out, corners, view,
					start + along * (part.u0 / 100.0) + up * (part.v0 / 100.0)
						+ inward * (part.d0 / 100.0),
					along * ((part.u1 - part.u0) / 100.0),
					up * ((part.v1 - part.v0) / 100.0),
					inward * ((part.d1 - part.d0) / 100.0),
					cursor ? kCursorTile : part.tile);
			}
			return quads;
		}

		/**
		 * @brief Write an object: a cube cut into grid cells, or a piece of
		 * furniture.
		 * @param out The OBJ text.
		 * @param corners Corners written so far, updated.
		 * @param view The view direction.
		 * @param floorCorner The corner of the floor at the left wall and
		 * the far wall, in metres.
		 * @param item The object.
		 * @param cursor True to draw it in the cursor color.
		 * @param wallColor The wall color, for partitions and columns.
		 * @param roomHeight The height of the walls, for partitions and
		 * columns, in centimetres.
		 * @return The number of cells or quads written.
		 */
		std::size_t writeItem(std::ostringstream &out, std::size_t &corners,
							  int view, Vec3 floorCorner, const Block &item,
							  bool cursor, int wallColor, int roomHeight)
		{
			if (isFullHeight(item.kind)) {
				return writeStructure(out, corners, view, floorCorner, item,
									  cursor, wallColor, roomHeight);
			}
			if (item.kind == ItemKind::Cube) {
				return writeBlock(out, corners, view, floorCorner, item,
								  cursor ? kCursorTile : kBlockTile);
			}
			return writeFurniture(out, corners, view, floorCorner, item,
								  cursor);
		}
	}	 // namespace

	Dimensions clamp(Dimensions d)
	{
		d.widthCentimetres = std::clamp(
			d.widthCentimetres, kMinSideCentimetres, kMaxSideCentimetres);
		d.lengthCentimetres = std::clamp(
			d.lengthCentimetres, kMinSideCentimetres, kMaxSideCentimetres);
		d.heightCentimetres = std::clamp(
			d.heightCentimetres, kMinHeightCentimetres, kMaxHeightCentimetres);
		return d;
	}

	int cellsAlong(int centimetres)
	{
		return std::max(0, (centimetres + kCellCentimetres - 1)
							   / kCellCentimetres);
	}

	std::string formatHundredths(long long hundredths)
	{
		const long long rest = hundredths % 100;
		return std::to_string(hundredths / 100) + (rest < 10 ? ",0" : ",")
			+ std::to_string(rest);
	}

	std::string formatMetres(int centimetres)
	{
		return formatHundredths(centimetres) + " m";
	}

	std::string describe(const Dimensions &d)
	{
		const long long width  = d.widthCentimetres;
		const long long length = d.lengthCentimetres;

		// In hundredths: 1 m² = 10 000 cm², 1 m³ = 1 000 000 cm³.
		return "Sol : " + formatHundredths(width * length / 100)
			+ " m²   Volume : "
			+ formatHundredths(width * length * d.heightCentimetres / 10000)
			+ " m³   Quadrillage 25 cm : "
			+ std::to_string(cellsAlong(d.widthCentimetres)) + " x "
			+ std::to_string(cellsAlong(d.lengthCentimetres)) + " carreaux";
	}

	std::string buildObj(const Dimensions &dimensions, int view,
						 ModelStats *stats)
	{
		return buildObj(dimensions, view, Layout {}, stats);
	}

	const char *wallColorName(int wallColor)
	{
		static const char *const kNames[kWallColorCount] = {
			"Crème", "Blanc", "Gris", "Bleu", "Vert", "Rose"
		};
		return kNames[wrapWallColor(wallColor)];
	}

	void wallColorShade(int wallColor, int &red, int &green, int &blue)
	{
		// The fill of the walls facing X, as in
		// tools/make_room_grid_texture.py.
		static const int kShades[kWallColorCount][3] = {
			{ 236, 231, 222 }, { 246, 246, 244 }, { 204, 206, 210 },
			{ 186, 208, 232 }, { 198, 224, 192 }, { 238, 200, 184 },
		};
		const int *shade = kShades[wrapWallColor(wallColor)];
		red				 = shade[0];
		green			 = shade[1];
		blue			 = shade[2];
	}

	std::string buildObj(const Dimensions &requested, int view,
						 const Layout &layout, ModelStats *stats)
	{
		const int wallColor = layout.wallColor;

		// Without the grid while this model is written.
		struct GridGuard {
			explicit GridGuard(bool grid)
			{
				gGrid = grid;
			}
			~GridGuard(void)
			{
				gGrid = true;
			}
		} gridGuard(layout.grid);
		const Dimensions room = clamp(requested);
		const int width		  = room.widthCentimetres;
		const int length	  = room.lengthCentimetres;
		const int height	  = room.heightCentimetres;
		view				  = wrapView(view);

		std::ostringstream out;
		out.setf(std::ios::fixed);
		out.precision(4);
		out << "# room " << width << " x " << length << " x " << height
			<< " cm, view " << view << ", 25 cm grid\n";

		std::size_t corners = 0;
		ModelStats counted;

		// The room is centred on the origin, floor at y = 0.
		const double w = width / 200.0;	   // half width, in metres
		const double l = length / 200.0;   // half length, in metres
		const Vec3 x { 1.0, 0.0, 0.0 };
		const Vec3 y { 0.0, 1.0, 0.0 };
		const Vec3 z { 0.0, 0.0, 1.0 };

		counted.floorCells = writeSurface(out, corners, view, { -w, 0, -l }, x,
										  width, z, length, kFloorTile);

		struct Wall {
			int index;		   ///< As in room/WallItems.hpp
			Vec3 origin;	   ///< Bottom corner
			Vec3 along;		   ///< Horizontal side
			int length;		   ///< Length of the horizontal side
			Vec3 outward;	   ///< From the inside to the outside
			int tile;		   ///< Texture tile
		};
		const Wall walls[] = {
			{ 0, { -w, 0, -l }, x, width, { 0, 0, -1 },
			  wallTile(wallColor, false) },	   // back
			{ 2, { -w, 0, l }, x, width, { 0, 0, 1 },
			  wallTile(wallColor, false) },	   // front
			{ 3, { -w, 0, -l }, z, length, { -1, 0, 0 },
			  wallTile(wallColor, true) },	  // left
			{ 1, { w, 0, -l }, z, length, { 1, 0, 0 },
			  wallTile(wallColor, true) },	  // right
		};

		// The wall items, with the one about to be placed last.
		std::vector<std::pair<WallItem, bool>> wallItems;
		for (const WallItem &item: layout.wallItems) {
			wallItems.emplace_back(item, false);
		}
		if (layout.wallCursor) {
			wallItems.emplace_back(*layout.wallCursor, true);
		}

		for (const Wall &wall: walls) {
			// A wall whose outer side faces the viewer would hide the inside.
			// Inside, every wall is kept.
			if (view != kInsideView && rotate(wall.outward, view).z > 1e-6) {
				continue;
			}
			// Doors and windows cut a hole in their wall.
			const auto inHole = [&](int u, int v) {
				for (const auto &[item, cursor]: wallItems) {
					const WallItemInfo &info = item.info();
					if (item.wall == wall.index && info.hole
						&& u >= item.offset
						&& u < item.offset + info.widthCells
						&& v >= item.bottom
						&& v < item.bottom + info.heightCells) {
						return true;
					}
				}
				return false;
			};
			counted.wallCells += writeSurface(out, corners, view, wall.origin,
											  wall.along, wall.length, y,
											  height, wall.tile, inHole);
			++counted.wallsDrawn;

			// The thickness: the outer face, with the same holes, and the
			// top.
			const double thickness = kWallThicknessCentimetres / 100.0;
			counted.wallEdgeCells += writeSurface(
				out, corners, view, wall.origin + wall.outward * thickness,
				wall.along, wall.length, y, height, wall.tile, inHole);
			counted.wallEdgeCells += writeSurface(
				out, corners, view, wall.origin + y * (height / 100.0),
				wall.along, wall.length, wall.outward,
				kWallThicknessCentimetres, wall.tile);

			const Vec3 inward = wall.outward * -1.0;
			for (const auto &[item, cursor]: wallItems) {
				if (item.wall == wall.index) {
					counted.wallItemQuads +=
						writeWallItem(out, corners, view, wall.origin,
									  wall.along, inward, item, cursor);
				}
			}
		}

		// The corners of the walls: a post as thick as the walls, where a
		// wall that is drawn ends.
		{
			const double t = kWallThicknessCentimetres / 100.0;
			const bool drawn[4] = {
				view == kInsideView || rotate({ 0, 0, -1 }, view).z <= 1e-6,
				view == kInsideView || rotate({ 1, 0, 0 }, view).z <= 1e-6,
				view == kInsideView || rotate({ 0, 0, 1 }, view).z <= 1e-6,
				view == kInsideView || rotate({ -1, 0, 0 }, view).z <= 1e-6,
			};
			// Corner, then the two walls (as in room/WallItems.hpp) that
			// meet there.
			const struct {
				Vec3 low;
				int first, second;
			} posts[] = {
				{ { -w - t, 0, -l - t }, 0, 3 },
				{ { w, 0, -l - t }, 0, 1 },
				{ { w, 0, l }, 2, 1 },
				{ { -w - t, 0, l }, 2, 3 },
			};
			for (const auto &post: posts) {
				if (!drawn[post.first] && !drawn[post.second]) {
					continue;
				}
				const int tile = wallTile(wallColor, true);
				const int side = kWallThicknessCentimetres;
				const Vec3 h   = y * (height / 100.0);
				for (const Vec3 &start: { post.low, post.low + z * t }) {
					counted.wallEdgeCells += writeSurface(
						out, corners, view, start, x, side, y, height, tile);
				}
				for (const Vec3 &start: { post.low, post.low + x * t }) {
					counted.wallEdgeCells += writeSurface(
						out, corners, view, start, z, side, y, height, tile);
				}
				counted.wallEdgeCells += writeSurface(
					out, corners, view, post.low + h, x, side, z, side, tile);
			}
		}

		// The blocks, then the block about to be placed. Every one of them
		// stays inside the walls (see room::landing), so the size of the
		// model, and where guillaume puts it, does not change.
		for (const Block &block: layout.blocks) {
			counted.blockCells += writeItem(out, corners, view, { -w, 0, -l },
											block, false, wallColor, height);
		}
		if (layout.cursor) {
			counted.blockCells += writeItem(out, corners, view, { -w, 0, -l },
											*layout.cursor, true, wallColor,
											height);
		}

		if (stats != nullptr) {
			*stats = counted;
		}
		return out.str();
	}

	std::string writeModel(const Dimensions &dimensions, int view)
	{
		return writeModel(dimensions, view, Layout {});
	}

	std::string writeModel(const Dimensions &requested, int view,
						   const Layout &layout)
	{
		const Dimensions room = clamp(requested);
		const std::string obj = buildObj(room, view, layout);

		// The hash changes with the content (blocks, cursor, texture
		// layout), so a changed model never reuses a cached one.
		std::ostringstream name;
		name << "generated/room_" << room.widthCentimetres << 'x'
			 << room.lengthCentimetres << 'x' << room.heightCentimetres
			 << (view == kInsideView ? std::string("_inside")
									 : "_v" + std::to_string(wrapView(view)))
			 << '_' << std::hex << std::hash<std::string> {}(obj) << ".obj";
		const std::string path = name.str();

		// Already written: same name, same content.
		std::error_code error;
		if (std::filesystem::exists(path, error)) {
			return path;
		}
		std::filesystem::create_directories("generated", error);

		std::ofstream file(path);
		file << obj;
		file.close();
		return file ? path : std::string {};
	}

}	 // namespace app::room
