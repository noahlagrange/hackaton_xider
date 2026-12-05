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

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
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

		Vec3 operator+(Vec3 a, Vec3 b)
		{
			return { a.x + b.x, a.y + b.y, a.z + b.z };
		}

		Vec3 operator*(Vec3 a, double factor)
		{
			return { a.x * factor, a.y * factor, a.z * factor };
		}

		/// Tiles of assets/textures/room_grid.png, left to right, and the
		/// pixels of one tile.
		constexpr int kFloorTile  = 0;
		constexpr int kWallXTile  = 1;	  ///< Left and right walls
		constexpr int kWallZTile  = 2;	  ///< Back and front walls
		constexpr int kTileCount  = 3;
		constexpr int kTilePixels = 64;

		/**
		 * @brief Turn a point toward the viewer: a yaw around Y (-35° for
		 * view 0, then 90° more per view), then a 30° tilt around X.
		 *
		 * The viewer looks toward -Z, so the tilt lowers the front of the
		 * room and shows the floor from above.
		 */
		Vec3 rotate(Vec3 v, int view)
		{
			const double degree = std::numbers::pi / 180.0;
			const double yaw	= (-35.0 + 90.0 * view) * degree;
			const double pitch	= 30.0 * degree;

			const double x = v.x * std::cos(yaw) + v.z * std::sin(yaw);
			const double z = -v.x * std::sin(yaw) + v.z * std::cos(yaw);
			return { x, v.y * std::cos(pitch) - z * std::sin(pitch),
					 v.y * std::sin(pitch) + z * std::cos(pitch) };
		}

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
		 * @return The number of cells written.
		 */
		std::size_t writeSurface(std::ostringstream &out, std::size_t &corners,
								 int view, Vec3 origin, Vec3 alongU,
								 int lengthU, Vec3 alongV, int lengthV,
								 int tile)
		{
			std::size_t cells = 0;

			for (int u0 = 0; u0 < lengthU; u0 += kCellCentimetres) {
				const int u1 = std::min(u0 + kCellCentimetres, lengthU);
				for (int v0 = 0; v0 < lengthV; v0 += kCellCentimetres) {
					const int v1 = std::min(v0 + kCellCentimetres, lengthV);

					const std::pair<int, int> cell[] = {
						{ u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 }
					};
					for (const auto &[u, v]: cell) {
						const Vec3 p = rotate(origin + alongU * (u / 100.0)
												  + alongV * (v / 100.0),
											  view);
						const double fu =
							double(u - u0) / kCellCentimetres;
						const double fv =
							double(v - v0) / kCellCentimetres;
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

		/// The view, wrapped into 0 to kViewCount - 1.
		int wrapView(int view)
		{
			return ((view % kViewCount) + kViewCount) % kViewCount;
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

	std::string buildObj(const Dimensions &requested, int view,
						 ModelStats *stats)
	{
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
			Vec3 origin;	   ///< Bottom corner
			Vec3 along;		   ///< Horizontal side
			int length;		   ///< Length of the horizontal side
			Vec3 outward;	   ///< From the inside to the outside
			int tile;		   ///< Texture tile
		};
		const Wall walls[] = {
			{ { -w, 0, -l }, x, width, { 0, 0, -1 }, kWallZTile },	  // back
			{ { -w, 0, l }, x, width, { 0, 0, 1 }, kWallZTile },	  // front
			{ { -w, 0, -l }, z, length, { -1, 0, 0 }, kWallXTile },	  // left
			{ { w, 0, -l }, z, length, { 1, 0, 0 }, kWallXTile },	  // right
		};

		for (const Wall &wall: walls) {
			// A wall whose outer side faces the viewer would hide the inside.
			if (rotate(wall.outward, view).z > 1e-6) {
				continue;
			}
			counted.wallCells += writeSurface(out, corners, view, wall.origin,
											  wall.along, wall.length, y,
											  height, wall.tile);
			++counted.wallsDrawn;
		}

		if (stats != nullptr) {
			*stats = counted;
		}
		return out.str();
	}

	std::string writeModel(const Dimensions &requested, int view)
	{
		const Dimensions room = clamp(requested);
		const std::string path = "generated/room_"
			+ std::to_string(room.widthCentimetres) + "x"
			+ std::to_string(room.lengthCentimetres) + "x"
			+ std::to_string(room.heightCentimetres) + "_v"
			+ std::to_string(wrapView(view)) + ".obj";

		// Already written: the content only depends on the name.
		std::error_code error;
		if (std::filesystem::exists(path, error)) {
			return path;
		}
		std::filesystem::create_directories("generated", error);

		std::ofstream file(path);
		file << buildObj(room, view);
		file.close();
		return file ? path : std::string {};
	}

}	 // namespace app::room
