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
#include <string>
#include <vector>

/**
 * @file
 * @brief The 3D model of a room with a 25 cm grid, written as a Wavefront OBJ.
 *
 * guillaume's Mesh widget draws a model file, so the room is generated as an
 * OBJ file next to the executable and shown with
 * `Mesh::Builder::makeMesh(parent, path, kTexturePath)`.
 *
 * The room is a floor and four walls, without ceiling. Every surface is cut
 * into 25 cm x 25 cm cells, each mapped to one tile of
 * assets/textures/room_grid.png (made by tools/make_room_grid_texture.py),
 * which draws the grid lines. The model is turned toward the viewer (a yaw
 * that depends on the view, then a 30° tilt) and the walls that would hide
 * the inside are left out, like a cut-away dollhouse.
 *
 * Plain C++: no engine and no widget, so it is tested without a window.
 */

namespace app::room
{
	/// Size of one grid cell, in centimetres.
	inline constexpr int kCellCentimetres = 25;

	/// Smallest and largest width or length, in centimetres.
	inline constexpr int kMinSideCentimetres = 50;
	inline constexpr int kMaxSideCentimetres = 1500;

	/// Smallest and largest height, in centimetres.
	inline constexpr int kMinHeightCentimetres = 100;

	/// Thickness of the walls, outside the room: the dimensions are those
	/// of the inside, and the model is this much wider on every side.
	inline constexpr int kWallThicknessCentimetres = 10;
	inline constexpr int kMaxHeightCentimetres = 500;

	/// Number of view directions: the model turns by 90° per view.
	inline constexpr int kViewCount = 4;

	/// Number of wall colors (see wallColorName()).
	inline constexpr int kWallColorCount = 6;

	/// The grid texture, relative to the asset directory.
	inline constexpr const char *kTexturePath = "textures/room_grid.png";

	/// The view of RoomInsideScene: no rotation and all four walls, to
	/// stand inside the room.
	inline constexpr int kInsideView = -1;

	/**
	 * @brief The inside dimensions of a room, in centimetres.
	 */
	struct Dimensions {
		int widthCentimetres  = 400;	///< Along X (left to right)
		int lengthCentimetres = 500;	///< Along Z (front to back)
		int heightCentimetres = 250;	///< Along Y (floor to top of walls)

		/// Equal when the three dimensions are.
		bool operator==(const Dimensions &) const = default;
	};

	/**
	 * @brief What a generated model contains.
	 */
	struct ModelStats {
		std::size_t floorCells = 0;	   ///< Grid cells on the floor
		std::size_t wallCells  = 0;	   ///< Grid cells on the walls drawn
		std::size_t wallsDrawn = 0;	   ///< Walls kept by the cut-away (0-4)
		std::size_t blockCells = 0;	   ///< Cells or quads of the objects
									   ///< and cursor
		std::size_t wallItemQuads = 0;	  ///< Quads of the doors, windows
										  ///< and shelves
		std::size_t wallEdgeCells = 0;	  ///< Cells of the outer faces, the
										  ///< tops and the corners of the
										  ///< walls
	};


	/**
	 * @brief Keep each dimension within its limits.
	 * @param dimensions The requested dimensions.
	 * @return The dimensions, clamped.
	 */
	Dimensions clamp(Dimensions dimensions);

	/**
	 * @brief Number of grid cells along a side: a partial cell counts as one.
	 * @param centimetres The length of the side.
	 * @return The number of cells.
	 */
	int cellsAlong(int centimetres);

	/**
	 * @brief Write a number of hundredths with a decimal comma: 2050 gives
	 * "20,50".
	 * @param hundredths The number, in hundredths.
	 * @return The text.
	 */
	std::string formatHundredths(long long hundredths);

	/**
	 * @brief Write a length for people, in metres: "4,25 m".
	 * @param centimetres The length.
	 * @return The text.
	 */
	std::string formatMetres(int centimetres);

	/**
	 * @brief Floor area, volume and grid size of a room, in one line.
	 * @param dimensions The room.
	 * @return The text.
	 */
	std::string describe(const Dimensions &dimensions);

	/**
	 * @brief Build the OBJ text of a room.
	 * @param dimensions The room.
	 * @param view The view direction, 0 to kViewCount - 1 (wrapped), or
	 * kInsideView for the four walls without rotation.
	 * @param stats Filled with what the model contains, when not null.
	 * @return The OBJ file content.
	 */
	std::string buildObj(const Dimensions &dimensions, int view,
						 ModelStats *stats = nullptr);

	/**
	 * @brief Write the model of a room under generated/, in the working
	 * directory (the asset directory on desktop).
	 *
	 * The file name holds the dimensions, the view and a hash of the
	 * content, so a model already written is reused and a changed model
	 * always gets a new name: the resource provider caches models by path.
	 * @param dimensions The room.
	 * @param view The view direction, or kInsideView.
	 * @return The path to give to the Mesh widget, or an empty string when
	 * the file could not be written. room/Layout.hpp has the version with
	 * objects, wall items and wall color.
	 */
	std::string writeModel(const Dimensions &dimensions, int view);

	/**
	 * @brief The name of a wall color, for people.
	 * @param wallColor 0 to kWallColorCount - 1 (wrapped).
	 * @return "Crème", "Blanc", "Gris", "Bleu", "Vert" or "Rose".
	 */
	const char *wallColorName(int wallColor);

	/**
	 * @brief The main shade of a wall color, to show it on a button.
	 * @param wallColor 0 to kWallColorCount - 1 (wrapped).
	 * @param red, green, blue Set to the color, 0 to 255.
	 */
	void wallColorShade(int wallColor, int &red, int &green, int &blue);

}	 // namespace app::room
