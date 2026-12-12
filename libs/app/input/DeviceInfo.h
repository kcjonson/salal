#pragma once

#include <sitka/input/InputTypes.h>

#include <cstdint>
#include <string>

namespace app {

	// A device as Input lists it. A gamepad's name and model GUID come from the platform (or the dev
	// server, for a virtual pad) when it connects, since its InputEvent carries neither; the keyboard
	// and the mouse have no GUID. The GUID names a model, not a unit: two identical pads share one.
	struct DeviceInfo {
		sitka::DeviceId id;
		std::string		name;
		std::string		modelGuid;
	};

	// The one keyboard and the one mouse.
	inline constexpr sitka::DeviceId kKeyboard{.kind = sitka::DeviceKind::Keyboard};
	inline constexpr sitka::DeviceId kMouse{.kind = sitka::DeviceKind::Mouse};

	// The gamepad in pads[index].
	constexpr sitka::DeviceId padId(std::uint8_t index) {
		return {.kind = sitka::DeviceKind::Gamepad, .index = index};
	}

} // namespace app
