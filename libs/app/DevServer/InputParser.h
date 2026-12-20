#pragma once

// /api/input's events, parsed on the HTTP thread into the InputEvents the server queues for the
// accumulator. Each `ev` value is comma-separated; positions are logical pixels, the space the
// screenshot is in:
//   move,x,y                 down,x,y[,button]    up,x,y[,button]    click,x,y[,button] (move, down, up)
//   drag,x0,y0,x1,y1         (a move to x0,y0, the left button down, four moves along to x1,y1, up there)
//   scroll,x,y,delta         keydown,<key>        keyup,<key>        char,<codepoint>
//   pad,vpad<n>,<button>,down|up                  axis,vpad<n>,<axis>,<value>
//   connect,vpad<n>          disconnect,vpad<n>
// A button is left, right or middle. A key is a letter, a digit, F1 to F12, space, escape (esc),
// enter (return), tab, backspace, delete (del), insert, home, end, pageup, pagedown, up, down, left,
// right, or a modifier: shift, ctrl (control), alt or super, each its left-hand key; all without case.
// A codepoint is decimal, or hex after 0x or U+. Pad buttons and axes are
// foundation's GamepadButton and GamepadAxis names without case (a, leftbumper, dpadup; leftx,
// righttrigger), an axis value is in [-1, 1], and vpad0 to vpad3 are pads[16..19]. A virtual pad
// takes input only between its connect and its disconnect.
// Each pointer event (move, down, up, click, drag, scroll) is led by a PointerEnter, so the pointer
// it puts at x,y is in the window (InputSnapshot::pointerInWindow) until the real cursor's next enter
// or leave. The position holds until the real cursor's next move, button or scroll; a real leave
// meanwhile takes the pointer out of the window and leaves the position where it was injected.
// A modifier's keydown holds it, across requests, until its keyup. Key, button-down and button-up
// events (a click's and a drag's too) carry the held modifiers in mods, as GLFW's do, a modifier's own
// press with its bit and its release without; moves, scrolls and chars carry none, as GLFW's don't.
// The held key is what sets InputSnapshot::mods, through the accumulator.

#include <sitka/input/InputTypes.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace app::detail {

	// Which virtual pads are connected, by vpad number.
	using VirtualPads = std::array<bool, sitka::kMaxVirtualGamepads>;

	// What the injected devices hold from one request to the next.
	struct InjectedDevices {
		VirtualPads	 pads{};
		std::uint8_t mods = 0; // sitka::Mod bits of the modifiers held down
	};

	struct ParsedInput {
		std::vector<sitka::InputEvent> events; // unstamped; the app's clock stamps them as they join
		std::string					   error;  // empty when every event parsed
		std::string					   failed; // the event that didn't
	};

	// All or nothing: on an error there are no events and `devices` is as it was; otherwise it is as
	// the events leave it.
	ParsedInput parseInputEvents(std::span<const std::string> evs, InjectedDevices& devices);

} // namespace app::detail
