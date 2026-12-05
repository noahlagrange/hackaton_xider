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

#include <array>
#include <memory>
#include <string>

#include <guillaume/scene.hpp>

#include <guillaume/entities/mesh.hpp>
#include <guillaume/entities/text.hpp>
#include <guillaume/entities/view.hpp>

#include "room/RoomModel.hpp"

/**
 * @file
 * @brief The two scenes of the room tool: choose the dimensions, then see
 * the room.
 */

namespace app::scenes
{
	/**
	 * @brief The start-up scene: width, length and height of a room, with a
	 * live 3D preview.
	 *
	 * Each dimension changes by 25 cm (one grid cell) or 1 m, and every
	 * change regenerates the preview. "Créer la salle" stores the dimensions
	 * in context().room and opens RoomScene.
	 */
	class RoomSetupScene: public guillaume::Scene
	{
		public:
		using guillaume::Scene::Scene;

		/**
		 * @brief Build the form and the preview.
		 */
		void onEnter(void) override;

		/**
		 * @brief Remove the widgets.
		 */
		void onExit(void) override;

		private:
		/**
		 * @brief Build the row of one dimension: label, -1 m, -25 cm, value,
		 * +25 cm, +1 m.
		 * @param parent The column of the form.
		 * @param index 0 width, 1 length, 2 height.
		 * @return The row.
		 */
		std::shared_ptr<guillaume::entities::View>
			makeDimensionRow(const std::shared_ptr<guillaume::entities::View>
								 &parent,
							 std::size_t index);

		/**
		 * @brief Build the row of wall colors: one swatch button per color.
		 * @param parent The column of the form.
		 * @return The row.
		 */
		std::shared_ptr<guillaume::entities::View>
			makeWallColorRow(const std::shared_ptr<guillaume::entities::View>
								 &parent);

		/**
		 * @brief Show the current dimensions and regenerate the preview.
		 */
		void refresh(void);

		room::Dimensions _dimensions;	 ///< The dimensions being edited
		int _wallColor = 0;				 ///< The wall color being chosen
		std::shared_ptr<guillaume::entities::View> _page;	 ///< Root column
		std::array<std::shared_ptr<guillaume::entities::Text>, 3>
			_values;	///< Width, length and height values
		std::shared_ptr<guillaume::entities::Text>
			_summary;	 ///< Floor area, volume and grid size
		std::shared_ptr<guillaume::entities::Mesh>
			_preview;	 ///< The 3D preview
	};

	/**
	 * @brief The room created from the chosen dimensions, with its 25 cm
	 * grid.
	 *
	 * Shows the model of context().room large, its dimensions and grid, a
	 * button that turns the view by 90° and a button back to the form.
	 */
	class RoomScene: public guillaume::Scene
	{
		public:
		using guillaume::Scene::Scene;

		/**
		 * @brief Build the room view.
		 */
		void onEnter(void) override;

		/**
		 * @brief Remove the widgets.
		 */
		void onExit(void) override;

		private:
		/**
		 * @brief Regenerate the model for the current view.
		 */
		void showModel(void);

		std::shared_ptr<guillaume::entities::View> _page;	 ///< Root column
		std::shared_ptr<guillaume::entities::Mesh> _model;	 ///< The room
		std::shared_ptr<guillaume::entities::Text>
			_viewLabel;	   ///< Which view is shown
	};

}	 // namespace app::scenes
