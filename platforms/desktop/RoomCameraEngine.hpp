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

#include <memory>
#include <set>

#include <evan/Engine.hpp>

#include <utility/event/event.hpp>
#include <utility/event/keyboard_event.hpp>
#include <utility/math/vector.hpp>

/**
 * @file
 * @brief The desktop engine, with the camera keys of the room scene.
 */

namespace app::desktop
{
	/**
	 * @brief evan::Engine with the camera controls used inside the room.
	 *
	 * While room controls are on (see setRoomControls()), the engine's own
	 * viewport controls are off and this class moves the camera:
	 * - W/S (Z/S on AZERTY), up/down arrows: walk forward and back, level;
	 * - A/D (Q/D on AZERTY), left/right arrows: step left and right;
	 * - Q and E (A and E on AZERTY): turn left and right. The camera does
 *   not turn: the turn is handed to the scene (takeTurn()), which turns
 *   the room around the viewer, so the UI panel never has to turn;
	 * - Ctrl and Shift: go up and down;
	 * - right mouse button held: look around, as with the engine's
	 *   controls;
	 * - I: asks for the panel, see takePanelRequest().
	 *
	 * GLFW names the keys after their place on a US keyboard, so the keys
	 * are where the comments above say on any layout.
	 */
	class RoomCameraEngine: public evan::Engine
	{
		public:
		using evan::Engine::Engine;

		/**
		 * @brief Turn the room controls on or off. Turning them on saves
		 * and turns off the engine's own viewport controls; turning them
		 * off gives them back.
		 * @param enabled True inside the room.
		 */
		void setRoomControls(bool enabled);

		/**
		 * @brief Whether I was pressed, with room controls on, since the
		 * last call.
		 * @return True once per press.
		 */
		bool takePanelRequest(void);

		/**
		 * @brief The viewer's turn (keys and mouse) since the last call.
		 * @return Radians, positive to the left.
		 */
		float takeTurn(void);

		/**
		 * @brief Poll the events like evan::Engine, and note the keys and
		 * the mouse on the way.
		 */
		void pollEvents() override;

		/**
		 * @brief Update like evan::Engine, then move the camera when room
		 * controls are on.
		 */
		void update() override;

		private:
		using KeyCode = utility::event::KeyboardEvent::KeyCode;

		/**
		 * @brief Note a key press or release, or a mouse event.
		 * @param event An event polled from the platform.
		 */
		void observe(const std::shared_ptr<utility::event::Event> &event);

		/**
		 * @brief Whether a key is held.
		 * @param key The key.
		 * @return True between its press and its release.
		 */
		bool isHeld(KeyCode key) const;

		/**
		 * @brief Move and turn the camera from the keys held and the mouse.
		 * @param seconds The frame duration.
		 */
		void moveCamera(float seconds);

		bool _roomControls	 = false;	 ///< True inside the room
		bool _savedCapture	 = true;	///< Engine controls before the room
		bool _panelRequested = false;	 ///< I pressed, not yet taken
		std::set<KeyCode> _held;		 ///< Keys held now
		bool _looking = false;			 ///< Right mouse button held
		utility::math::Vector2F _lastMouse;	   ///< Last mouse position
		float _lookYaw	 = 0.0f;	///< Mouse turn not applied yet, radians
		float _lookPitch = 0.0f;	///< Mouse tilt not applied yet, radians
		float _turn		 = 0.0f;	///< Turn not taken yet, radians
	};

}	 // namespace app::desktop
