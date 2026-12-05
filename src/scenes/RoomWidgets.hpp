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

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include <guillaume/scene.hpp>
#include <guillaume/theme.hpp>

#include <guillaume/entities/button.hpp>
#include <guillaume/entities/icon_button.hpp>
#include <guillaume/entities/text.hpp>
#include <guillaume/entities/view.hpp>

#include <utility/graphic/color.hpp>

/**
 * @file
 * @brief Small helpers that build the widgets of the room scenes: a page, a
 * row or column, a text and a button, each in one call.
 */

namespace app::scenes::ui
{
	/**
	 * @brief The root column of a scene, like HomeScene's: surface color,
	 * rounded corners, children on the left.
	 * @param scene The scene that owns the page.
	 * @return The page.
	 */
	std::shared_ptr<guillaume::entities::View>
		makePage(guillaume::Scene &scene);

	/**
	 * @brief A view without background inside `parent`: a row (children
	 * centred vertically) or a column (children on the left).
	 * @param scene The scene.
	 * @param parent The view the new one is placed in.
	 * @param axis Horizontal for a row, Vertical for a column.
	 * @param spacing The space between the children.
	 * @return The view.
	 */
	std::shared_ptr<guillaume::entities::View>
		makeNested(guillaume::Scene &scene,
				   const std::shared_ptr<guillaume::entities::View> &parent,
				   guillaume::entities::View::Axis axis, float spacing);

	/**
	 * @brief A text. guillaume cannot update a text created empty (its GPU
	 * mesh has no vertices), so always give the real content.
	 * @param scene The scene.
	 * @param parent The view the text is placed in.
	 * @param content The text.
	 * @param role The type role (size and weight).
	 * @param color The color role.
	 * @return The text.
	 */
	std::shared_ptr<guillaume::entities::Text>
		makeText(guillaume::Scene &scene,
				 const std::shared_ptr<guillaume::entities::View> &parent,
				 const std::string &content, guillaume::theme::TypeRole role,
				 guillaume::SchemeColorRole color =
					 guillaume::SchemeColorRole::OnSurface);

	/**
	 * @brief A small round button, with an icon or not.
	 * @param scene The scene.
	 * @param parent The view the button is placed in.
	 * @param label The text of the button.
	 * @param icon A Material Symbols name, or "" for no icon.
	 * @param color The style: Filled, Tonal, Outlined, Elevated or Text.
	 * @param onClick What a click does.
	 * @param background Replaces the theme's container color, when given.
	 * @param content Replaces the theme's label and icon color, when given.
	 * @return The button.
	 */
	std::shared_ptr<guillaume::entities::Button>
		makeButton(guillaume::Scene &scene,
				   const std::shared_ptr<guillaume::entities::View> &parent,
				   const std::string &label, const std::string &icon,
				   guillaume::entities::Button::Color color,
				   std::function<void(void)> onClick,
				   std::optional<utility::graphic::Color32Bit> background =
					   std::nullopt,
				   std::optional<utility::graphic::Color32Bit> content =
					   std::nullopt);

	/**
	 * @brief A round button that shows an icon only, for compact panels.
	 * @param scene The scene.
	 * @param parent The view the button is placed in.
	 * @param icon A Material Symbols name, for example "arrow_back".
	 * @param variant Standard, Filled, Tonal or Outlined.
	 * @param onClick What a click does.
	 * @return The button.
	 */
	std::shared_ptr<guillaume::entities::IconButton>
		makeIconOnly(guillaume::Scene &scene,
					 const std::shared_ptr<guillaume::entities::View> &parent,
					 const std::string &icon,
					 guillaume::entities::IconButton::Variant variant,
					 std::function<void(void)> onClick);

	/**
	 * @brief A text in a box of fixed width, so the widgets after it line
	 * up from one row to the next, whatever the length of the text.
	 * @param scene The scene.
	 * @param parent The row the box is placed in.
	 * @param width The width of the box.
	 * @param content The text.
	 * @param role The type role.
	 * @param text Set to the text inside the box, to update it later.
	 * @return The box.
	 */
	std::shared_ptr<guillaume::entities::View>
		makeFixedText(guillaume::Scene &scene,
					  const std::shared_ptr<guillaume::entities::View> &parent,
					  float width, const std::string &content,
					  guillaume::theme::TypeRole role,
					  std::shared_ptr<guillaume::entities::Text> *text =
						  nullptr);

}	 // namespace app::scenes::ui
