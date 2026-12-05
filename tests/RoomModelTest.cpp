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
 * @brief Tests of the room model (src/room/RoomModel.*), without a window.
 */

#include <cstddef>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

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

		const std::size_t cells = stats.floorCells + stats.wallCells;
		expect(countLines(obj, "v") == cells * 4, "four corners per cell");
		expect(countLines(obj, "vt") == cells * 4,
			   "one texture coordinate per corner");
		expect(countLines(obj, "f") == cells * 2, "two triangles per cell");
	}

	// Views turn the model: view 0 and view 1 differ, view 4 is view 0.
	expect(buildObj(room, 0) != buildObj(room, 1), "views differ");
	expect(buildObj(room, 0) == buildObj(room, 4),
		   "the view wraps after four turns");

	if (failures == 0) {
		std::cout << "room model: all checks passed" << std::endl;
		return 0;
	}
	return 1;
}
