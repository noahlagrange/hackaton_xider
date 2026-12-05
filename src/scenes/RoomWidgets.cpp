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

#include "scenes/RoomWidgets.hpp"

#include <utility/graphic/pose.hpp>

namespace app::scenes::ui
{
	namespace entities = guillaume::entities;

	using guillaume::SchemeColorRole;
	using utility::graphic::PoseF;
	using Axis	 = entities::View::Axis;
	using Button = entities::Button;
	using Glyph	 = guillaume::components::Glyph;

	std::shared_ptr<entities::View> makePage(guillaume::Scene &scene)
	{
		entities::View::Builder builder(scene.getComponentRegistry(),
										scene.getEntityRegistry());
		auto page = builder.makeColorView(
			nullptr, PoseF(),
			guillaume::getActiveColor(SchemeColorRole::Surface), {});
		page->setAxis(Axis::Vertical)
			.setCrossAxisAlignment(entities::View::CrossAxisAlignment::Start)
			.setSpacing(20.0f)
			.setPadding(32.0f)
			.setBorderRadius(28.0f);
		return page;
	}

	std::shared_ptr<entities::View>
		makeNested(guillaume::Scene &scene,
				   const std::shared_ptr<entities::View> &parent, Axis axis,
				   float spacing)
	{
		entities::View::Builder builder(scene.getComponentRegistry(),
										*parent);
		auto view = builder.makeDefaultView(parent, PoseF(), {});
		view->setAxis(axis)
			.setCrossAxisAlignment(
				axis == Axis::Horizontal
					? entities::View::CrossAxisAlignment::Center
					: entities::View::CrossAxisAlignment::Start)
			.setSpacing(spacing);
		return view;
	}

	std::shared_ptr<entities::Text>
		makeText(guillaume::Scene &scene,
				 const std::shared_ptr<entities::View> &parent,
				 const std::string &content, guillaume::theme::TypeRole role,
				 SchemeColorRole color)
	{
		entities::Text::Builder builder(scene.getComponentRegistry(),
										*parent);
		return builder.makeText(parent, content, role,
								guillaume::getActiveColor(color));
	}

	std::shared_ptr<Button>
		makeButton(guillaume::Scene &scene,
				   const std::shared_ptr<entities::View> &parent,
				   const std::string &label, const std::string &icon,
				   Button::Color color, std::function<void(void)> onClick,
				   std::optional<utility::graphic::Color32Bit> background,
				   std::optional<utility::graphic::Color32Bit> content)
	{
		Button::Builder builder(scene.getComponentRegistry(), *parent);
		auto button = icon.empty()
			? builder.makeButton(parent, label, std::move(onClick), color,
								 Button::Shape::Round, Button::Size::Small,
								 false)
			: builder.makeIconButton(parent, label, icon,
									 Glyph::Style::Outlined,
									 std::move(onClick), color,
									 Button::Shape::Round, Button::Size::Small,
									 false);
		button->setContainerColorOverride(background);
		button->setContentColorOverride(content);
		return button;
	}

	std::shared_ptr<entities::IconButton>
		makeIconOnly(guillaume::Scene &scene,
					 const std::shared_ptr<entities::View> &parent,
					 const std::string &icon,
					 entities::IconButton::Variant variant,
					 std::function<void(void)> onClick)
	{
		entities::IconButton::Builder builder(scene.getComponentRegistry(),
											  *parent);
		return builder.makeIconButton(parent, icon, std::move(onClick),
									  variant,
									  entities::IconButton::Size::Small);
	}

	std::shared_ptr<entities::View>
		makeFixedText(guillaume::Scene &scene,
					  const std::shared_ptr<entities::View> &parent,
					  float width, const std::string &content,
					  guillaume::theme::TypeRole role,
					  std::shared_ptr<entities::Text> *text)
	{
		auto box   = makeNested(scene, parent, Axis::Horizontal, 0.0f);
		auto label = makeText(scene, box, content, role);
		box->setFixedWidth(width);
		box->setEntities({ label });
		if (text != nullptr) {
			*text = label;
		}
		return box;
	}

}	 // namespace app::scenes::ui
