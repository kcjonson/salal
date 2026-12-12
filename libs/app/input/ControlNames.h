#pragma once

// Each control's name as files spell it: foundation's enumerator names ("Space", "A", "LeftShift";
// "Left", "Button4"; "A", "DpadUp"; "LeftX", "RightTrigger"). They stay put across builds where the
// enum values, which follow GLFW's order, may not. What a player sees is Input::keyName's.

#include <sitka/input/InputTypes.h>

#include <optional>
#include <string_view>

namespace app {

	// Empty for a value out of range.
	std::string_view controlName(sitka::Key key);
	std::string_view controlName(sitka::MouseButton button);
	std::string_view controlName(sitka::GamepadButton button);
	std::string_view controlName(sitka::GamepadAxis axis);

	// The control a name names, in any case; nullopt for a name that isn't one. Defined for Key,
	// MouseButton, GamepadButton and GamepadAxis.
	template <typename Control>
	std::optional<Control> controlNamed(std::string_view name);
	template <>
	std::optional<sitka::Key> controlNamed<sitka::Key>(std::string_view name);
	template <>
	std::optional<sitka::MouseButton> controlNamed<sitka::MouseButton>(std::string_view name);
	template <>
	std::optional<sitka::GamepadButton> controlNamed<sitka::GamepadButton>(std::string_view name);
	template <>
	std::optional<sitka::GamepadAxis> controlNamed<sitka::GamepadAxis>(std::string_view name);

} // namespace app
