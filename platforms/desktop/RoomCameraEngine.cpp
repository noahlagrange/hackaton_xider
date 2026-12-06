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

#include "RoomCameraEngine.hpp"

#include <cmath>
#include <utility>

#include <utility/engine.hpp>
#include <utility/event/mouse_button_event.hpp>
#include <utility/event/mouse_motion_event.hpp>
#include <utility/graphic/pose.hpp>
#include <utility/graphic/view.hpp>

namespace app::desktop
{
	namespace
	{
		/// Walking speed, in units (cm) per second.
		constexpr float kWalkSpeed = 100.0f;
		/// Turning speed of Q and E, in radians per second (90°/s).
		constexpr float kTurnSpeed = 1.5707964f;
		/// Mouse look, in radians per pixel.
		constexpr float kLookSpeed = 0.004f;

		struct Vec3 {
			float x = 0.0f;
			float y = 0.0f;
			float z = 0.0f;
		};

		struct Quat {
			float x = 0.0f;
			float y = 0.0f;
			float z = 0.0f;
			float w = 1.0f;
		};

		Vec3 cross(Vec3 a, Vec3 b)
		{
			return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
					 a.x * b.y - a.y * b.x };
		}

		Quat multiply(Quat a, Quat b)
		{
			return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
					 a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
					 a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
					 a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
		}

		Quat normalize(Quat q)
		{
			const float length =
				std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
			if (length <= 0.0f) {
				return {};
			}
			return { q.x / length, q.y / length, q.z / length, q.w / length };
		}

		/// A rotation of `angle` radians around a unit axis.
		Quat aroundAxis(Vec3 axis, float angle)
		{
			const float s = std::sin(angle / 2.0f);
			return { axis.x * s, axis.y * s, axis.z * s, std::cos(angle / 2.0f) };
		}

		/// v turned by q.
		Vec3 rotate(Quat q, Vec3 v)
		{
			const Vec3 u { q.x, q.y, q.z };
			Vec3 t = cross(u, v);
			t	   = { 2.0f * t.x, 2.0f * t.y, 2.0f * t.z };
			const Vec3 c = cross(u, t);
			return { v.x + q.w * t.x + c.x, v.y + q.w * t.y + c.y,
					 v.z + q.w * t.z + c.z };
		}

		/// v without its vertical part, made unit long (or zero).
		Vec3 level(Vec3 v)
		{
			const float length = std::sqrt(v.x * v.x + v.z * v.z);
			if (length < 1e-4f) {
				return {};
			}
			return { v.x / length, 0.0f, v.z / length };
		}
	}	 // namespace

	void RoomCameraEngine::setRoomControls(bool enabled)
	{
		if (enabled == _roomControls) {
			return;
		}
		_roomControls = enabled;
		_held.clear();
		_looking	   = false;
		_lookYaw	   = 0.0f;
		_lookPitch	   = 0.0f;
		_panelRequested = false;
		_turn			= 0.0f;
		if (enabled) {
			_savedCapture = shouldCaptureViewportInput();
			setShouldCaptureViewportInput(false);

			// Start level, facing -Z: the scene turns the room, not the
			// camera.
			const utility::graphic::ViewF current = getView();
			for (std::size_t index = 0;
				 index < _swapchainContext->getViewCount(); ++index) {
				const utility::graphic::ViewF view =
					_swapchainContext->getView(index);
				_swapchainContext->setView(
					index,
					utility::graphic::ViewF(
						utility::graphic::PoseF(
							current.getPose().getPosition(),
							utility::graphic::OrientationF(0.0f, 0.0f, 0.0f,
														   1.0f)),
						view.getFieldOfView(), view.getViewportSize(),
						view.getNearPlane(), view.getFarPlane()));
			}
		} else {
			setShouldCaptureViewportInput(_savedCapture);
		}
	}

	float RoomCameraEngine::takeTurn(void)
	{
		return std::exchange(_turn, 0.0f);
	}

	bool RoomCameraEngine::takePanelRequest(void)
	{
		return std::exchange(_panelRequested, false);
	}

	// evan hands every polled event to the callback guillaume set: wrap it
	// for the duration of the poll to see the events too.
	void RoomCameraEngine::pollEvents()
	{
		Handler &callback		= getEventCallback();
		const Handler forwarded = callback;
		callback = [this, forwarded](std::shared_ptr<utility::event::Event> &event) {
			observe(event);
			if (forwarded) {
				forwarded(event);
			}
		};
		evan::Engine::pollEvents();
		callback = forwarded;
	}

	void RoomCameraEngine::observe(
		const std::shared_ptr<utility::event::Event> &event)
	{
		if (!_roomControls) {
			return;
		}

		if (auto key = std::dynamic_pointer_cast<utility::event::KeyboardEvent>(
				event)) {
			const KeyCode code = key->getKeycode();
			if (key->getIsDownEvent()) {
				// The I press, not its repeats nor the polled state.
				if (code == KeyCode::I && !_held.contains(KeyCode::I)) {
					_panelRequested = true;
				}
				_held.insert(code);
			} else {
				_held.erase(code);
			}
			return;
		}

		if (auto button =
				std::dynamic_pointer_cast<utility::event::MouseButtonEvent>(
					event)) {
			if (button->getButton()
				== utility::event::MouseButtonEvent::Button::Right) {
				_looking   = button->isButtonPressed();
				_lastMouse = button->getPosition();
			}
			return;
		}

		if (auto motion =
				std::dynamic_pointer_cast<utility::event::MouseMotionEvent>(
					event)) {
			const auto position = motion->getPosition();
			if (_looking) {
				_lookYaw -= (position.x - _lastMouse.x) * kLookSpeed;
				_lookPitch -= (position.y - _lastMouse.y) * kLookSpeed;
			}
			_lastMouse = position;
		}
	}

	bool RoomCameraEngine::isHeld(KeyCode key) const
	{
		return _held.contains(key);
	}

	void RoomCameraEngine::update()
	{
		evan::Engine::update();
		if (_roomControls) {
			moveCamera(getDeltaTime());
		}
	}

	// Hand the turn to the scene, tilt around the camera's own right, walk
	// level, and go up and down along the vertical.
	void RoomCameraEngine::moveCamera(float seconds)
	{
		float turn = std::exchange(_lookYaw, 0.0f);
		const float tilt = std::exchange(_lookPitch, 0.0f);
		if (isHeld(KeyCode::Q)) {
			turn += kTurnSpeed * seconds;
		}
		if (isHeld(KeyCode::E)) {
			turn -= kTurnSpeed * seconds;
		}

		Vec3 walk;
		const auto step = [&walk](Vec3 direction, float sign) {
			walk.x += direction.x * sign;
			walk.y += direction.y * sign;
			walk.z += direction.z * sign;
		};

		const utility::graphic::ViewF current = getView();
		const auto &pose					  = current.getPose();
		const auto &orientation				  = pose.getOrientation();
		Quat q { orientation.x, orientation.y, orientation.z, orientation.w };
		_turn += turn;
		q = normalize(multiply(q, aroundAxis({ 1.0f, 0.0f, 0.0f }, tilt)));

		const Vec3 forward = level(rotate(q, { 0.0f, 0.0f, -1.0f }));
		const Vec3 right   = level(rotate(q, { 1.0f, 0.0f, 0.0f }));
		const Vec3 up { 0.0f, 1.0f, 0.0f };
		if (isHeld(KeyCode::W) || isHeld(KeyCode::Up)) {
			step(forward, 1.0f);
		}
		if (isHeld(KeyCode::S) || isHeld(KeyCode::Down)) {
			step(forward, -1.0f);
		}
		if (isHeld(KeyCode::D) || isHeld(KeyCode::Right)) {
			step(right, 1.0f);
		}
		if (isHeld(KeyCode::A) || isHeld(KeyCode::Left)) {
			step(right, -1.0f);
		}
		if (isHeld(KeyCode::LeftControl) || isHeld(KeyCode::RightControl)) {
			step(up, 1.0f);
		}
		if (isHeld(KeyCode::LeftShift) || isHeld(KeyCode::RightShift)) {
			step(up, -1.0f);
		}

		const float distance = kWalkSpeed * seconds;
		const auto &position = pose.getPosition();
		const utility::graphic::PoseF moved(
			utility::graphic::PositionF(position.getX() + walk.x * distance,
										position.getY() + walk.y * distance,
										position.getZ() + walk.z * distance),
			utility::graphic::OrientationF(q.x, q.y, q.z, q.w));

		for (std::size_t index = 0; index < _swapchainContext->getViewCount();
			 ++index) {
			const utility::graphic::ViewF view =
				_swapchainContext->getView(index);
			_swapchainContext->setView(
				index, utility::graphic::ViewF(moved, view.getFieldOfView(),
											   view.getViewportSize(),
											   view.getNearPlane(),
											   view.getFarPlane()));
		}
	}

}	 // namespace app::desktop
