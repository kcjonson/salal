#include "platform/Gamepads.h"

namespace app {

	void GamepadTracker::connect(const DeviceInfo& pad, double time, PlatformEvents& events) {
		if (pad.id.kind != sitka::DeviceKind::Gamepad || pad.id.index >= pads.size() || pads[pad.id.index].connected) {
			return;
		}
		pads[pad.id.index].connected = true;
		events.deviceConnected(pad, time);
	}

	void GamepadTracker::disconnect(std::uint8_t index, double time, PlatformEvents& events) {
		if (!connected(index)) {
			return;
		}
		pads[index] = {};
		events.deviceDisconnected(padId(index), time);
	}

	void GamepadTracker::sample(std::uint8_t index, const GamepadSample& now, double time, PlatformEvents& events) {
		if (!connected(index)) {
			return;
		}
		GamepadSample& last = pads[index].last;
		for (std::size_t button = 0; button < now.buttons.size(); ++button) {
			if (now.buttons[button] != last.buttons[button]) {
				events.inputEvent(
					{.type = now.buttons[button] ? sitka::InputEvent::Type::ButtonDown : sitka::InputEvent::Type::ButtonUp,
					 .device = padId(index),
					 .time = time,
					 .button = static_cast<sitka::GamepadButton>(button)}
				);
			}
		}
		for (std::size_t axis = 0; axis < now.axes.size(); ++axis) {
			if (now.axes[axis] != last.axes[axis]) {
				events.inputEvent(
					{.type = sitka::InputEvent::Type::Axis,
					 .device = padId(index),
					 .time = time,
					 .axis = static_cast<sitka::GamepadAxis>(axis),
					 .value = now.axes[axis]}
				);
			}
		}
		last = now;
	}

	bool GamepadTracker::connected(std::uint8_t index) const {
		return index < pads.size() && pads[index].connected;
	}

} // namespace app
