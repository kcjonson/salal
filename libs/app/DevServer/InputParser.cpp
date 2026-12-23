#include "DevServer/InputParser.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <utility>

namespace app::detail {

	namespace {

		using sitka::DeviceId;
		using sitka::DeviceKind;
		using sitka::InputEvent;
		using sitka::Key;
		using Type = InputEvent::Type;

		static_assert(static_cast<int>(Key::Z) - static_cast<int>(Key::A) == 25, "A to Z are contiguous");
		static_assert(static_cast<int>(Key::Num9) - static_cast<int>(Key::Num0) == 9, "Num0 to Num9 are contiguous");
		static_assert(static_cast<int>(Key::F12) - static_cast<int>(Key::F1) == 11, "F1 to F12 are contiguous");

		constexpr DeviceId kKeyboard{.kind = DeviceKind::Keyboard};
		constexpr DeviceId kMouse{.kind = DeviceKind::Mouse};
		constexpr int	   kDragSteps = 4; // a drag's moves between its press and its release

		constexpr std::array<std::string_view, static_cast<std::size_t>(sitka::GamepadButton::Count)> kButtonNames{
			"a",
			"b",
			"x",
			"y",
			"leftbumper",
			"rightbumper",
			"back",
			"start",
			"guide",
			"leftthumb",
			"rightthumb",
			"dpadup",
			"dpadright",
			"dpaddown",
			"dpadleft",
		};
		constexpr std::array<std::string_view, static_cast<std::size_t>(sitka::GamepadAxis::Count)> kAxisNames{
			"leftx",
			"lefty",
			"rightx",
			"righty",
			"lefttrigger",
			"righttrigger",
		};

		// The tables are read by position, so a name left out (an enum value added before Count) would
		// leave an empty name, which an empty field matches.
		template <std::size_t N>
		constexpr bool everyNameSet(const std::array<std::string_view, N>& names) {
			for (const std::string_view name : names) {
				if (name.empty()) {
					return false;
				}
			}
			return true;
		}
		static_assert(everyNameSet(kButtonNames), "a name for every GamepadButton, in its order");
		static_assert(everyNameSet(kAxisNames), "a name for every GamepadAxis, in its order");

		constexpr std::array<std::pair<std::string_view, Key>, 23> kNamedKeys{{
			{"shift", Key::LeftShift},
			{"ctrl", Key::LeftControl},
			{"control", Key::LeftControl},
			{"alt", Key::LeftAlt},
			{"super", Key::LeftSuper},
			{"space", Key::Space},
			{"escape", Key::Escape},
			{"esc", Key::Escape},
			{"enter", Key::Enter},
			{"return", Key::Enter},
			{"tab", Key::Tab},
			{"backspace", Key::Backspace},
			{"delete", Key::Delete},
			{"del", Key::Delete},
			{"insert", Key::Insert},
			{"home", Key::Home},
			{"end", Key::End},
			{"pageup", Key::PageUp},
			{"pagedown", Key::PageDown},
			{"up", Key::Up},
			{"down", Key::Down},
			{"left", Key::Left},
			{"right", Key::Right},
		}};

		// The Mod bit a modifier key holds, 0 for any other key.
		std::uint8_t modifierBit(Key key) {
			switch (key) {
				case Key::LeftShift:
					return sitka::ModShift;
				case Key::LeftControl:
					return sitka::ModControl;
				case Key::LeftAlt:
					return sitka::ModAlt;
				case Key::LeftSuper:
					return sitka::ModSuper;
				default:
					return 0;
			}
		}

		std::string lowered(std::string_view text) {
			std::string out(text);
			std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return out;
		}

		std::vector<std::string_view> splitFields(std::string_view ev) {
			std::vector<std::string_view> fields;
			std::size_t					  start = 0;
			while (true) {
				const std::size_t comma = ev.find(',', start);
				fields.push_back(ev.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start));
				if (comma == std::string_view::npos) {
					return fields;
				}
				start = comma + 1;
			}
		}

		std::optional<float> parseFloat(std::string_view text) {
			if (text.empty()) {
				return std::nullopt;
			}
			const std::string copy(text);
			char*			  end = nullptr;
			const float		  value = std::strtof(copy.c_str(), &end);
			if (end != copy.c_str() + copy.size() || !std::isfinite(value)) {
				return std::nullopt;
			}
			return value;
		}

		std::optional<Key> keyFromName(std::string_view name) {
			if (name.size() == 1) {
				const auto c = static_cast<unsigned char>(name[0]);
				if (std::isalpha(c) != 0) {
					return static_cast<Key>(static_cast<int>(Key::A) + (std::tolower(c) - 'a'));
				}
				if (std::isdigit(c) != 0) {
					return static_cast<Key>(static_cast<int>(Key::Num0) + (c - '0'));
				}
				return std::nullopt;
			}
			const std::string lower = lowered(name);
			const auto		  named = std::ranges::find(kNamedKeys, std::string_view(lower), &std::pair<std::string_view, Key>::first);
			if (named != kNamedKeys.end()) {
				return named->second;
			}
			int function = 0;
			if (lower.size() > 1 && lower[0] == 'f') {
				const auto [end, ec] = std::from_chars(lower.data() + 1, lower.data() + lower.size(), function);
				if (ec != std::errc{} || end != lower.data() + lower.size()) {
					function = 0;
				}
			}
			if (function >= 1 && function <= 12) {
				return static_cast<Key>(static_cast<int>(Key::F1) + (function - 1));
			}
			return std::nullopt;
		}

		// Decimal, or hex after 0x or U+; a Unicode scalar value, so no surrogates.
		std::optional<char32_t> parseCodepoint(std::string_view text) {
			int base = 10;
			if (text.size() > 2 && (text.starts_with("0x") || text.starts_with("0X") || text.starts_with("U+") || text.starts_with("u+"))) {
				text.remove_prefix(2);
				base = 16;
			}
			std::uint32_t value = 0;
			const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value, base);
			if (text.empty() || ec != std::errc{} || end != text.data() + text.size() || value == 0 || value > 0x10FFFF ||
				(value >= 0xD800 && value <= 0xDFFF)) {
				return std::nullopt;
			}
			return static_cast<char32_t>(value);
		}

		template <std::size_t N>
		std::optional<std::size_t> indexOfName(const std::array<std::string_view, N>& names, std::string_view name) {
			const std::string lower = lowered(name);
			const auto		  found = std::ranges::find(names, std::string_view(lower));
			return found != names.end() ? std::optional(static_cast<std::size_t>(found - names.begin())) : std::nullopt;
		}

		// One event at a time, against the virtual pads and held modifiers as the events before it left them.
		class Parser {
		  public:
			explicit Parser(InjectedDevices& devices)
				: pads(devices.pads),
				  mods(devices.mods) {}

			// False, with `error` set, for an event that doesn't parse or doesn't apply.
			bool parse(std::string_view ev, std::vector<InputEvent>& out) {
				if (ev.empty()) {
					return fail("empty event");
				}
				fields = splitFields(ev);
				const std::string_view type = fields[0];
				if (type == "move" || type == "down" || type == "up" || type == "click" || type == "scroll") {
					return pointer(type, out);
				}
				if (type == "drag") {
					return dragAlong(out);
				}
				if (type == "keydown" || type == "keyup") {
					return key(type == "keydown" ? Type::KeyDown : Type::KeyUp, out);
				}
				if (type == "char") {
					return character(out);
				}
				if (type == "pad") {
					return padButton(out);
				}
				if (type == "axis") {
					return padAxis(out);
				}
				if (type == "connect" || type == "disconnect") {
					return connection(type == "connect", out);
				}
				return fail("unknown event type (expected move|down|up|click|drag|scroll|keydown|keyup|char|pad|axis|connect|disconnect)");
			}

			std::string error;

		  private:
			bool fail(std::string message) {
				error = std::move(message);
				return false;
			}

			bool fieldCount(std::size_t least, std::size_t most, std::string_view usage) {
				if (fields.size() < least || fields.size() > most) {
					return fail("expected " + std::string(usage));
				}
				return true;
			}

			// An injected pointer is over the window wherever the real cursor is, so each pointer event is led
			// by the PointerEnter a window system sends; the real cursor's next enter or leave says otherwise.
			static void enterWindow(std::vector<InputEvent>& out) { out.push_back({.type = Type::PointerEnter, .device = kMouse}); }

			bool pointer(std::string_view type, std::vector<InputEvent>& out) {
				const bool		  scroll = type == "scroll";
				const bool		  takesButton = type == "down" || type == "up" || type == "click";
				const std::string usage = std::string(type) + (scroll ? ",x,y,delta" : takesButton ? ",x,y[,left|right|middle]" : ",x,y");
				if (!fieldCount(3 + (scroll ? 1 : 0), 3 + (scroll || takesButton ? 1 : 0), usage)) {
					return false;
				}
				const std::optional<float> x = parseFloat(fields[1]);
				const std::optional<float> y = parseFloat(fields[2]);
				if (!x || !y) {
					return fail("non-numeric coordinates");
				}
				const InputEvent at{.device = kMouse, .position = {*x, *y}};
				if (scroll) {
					const std::optional<float> delta = parseFloat(fields[3]);
					if (!delta) {
						return fail("non-numeric scroll delta");
					}
					InputEvent wheel = at;
					wheel.type = Type::Scroll;
					wheel.mods = mods;
					wheel.scroll = {0.0F, *delta};
					enterWindow(out);
					out.push_back(wheel);
					return true;
				}
				sitka::MouseButton button = sitka::MouseButton::Left;
				if (fields.size() == 4) {
					if (fields[3] == "right") {
						button = sitka::MouseButton::Right;
					} else if (fields[3] == "middle") {
						button = sitka::MouseButton::Middle;
					} else if (fields[3] != "left") {
						return fail("unknown button (expected left|right|middle)");
					}
				}
				const auto make = [&](Type eventType) {
					InputEvent event = at;
					event.type = eventType;
					event.mouseButton = button;
					event.mods = eventType == Type::PointerMove ? 0 : mods;
					return event;
				};
				enterWindow(out);
				if (type == "move" || type == "click") {
					out.push_back(make(Type::PointerMove));
				}
				if (type == "down" || type == "click") {
					out.push_back(make(Type::PointerDown));
				}
				if (type == "up" || type == "click") {
					out.push_back(make(Type::PointerUp));
				}
				return true;
			}

			// A whole primary-button drag: a move to the start, the press, kDragSteps moves along the line
			// (the first past any threshold a few px wide), and the release at the end.
			bool dragAlong(std::vector<InputEvent>& out) {
				if (!fieldCount(5, 5, "drag,x0,y0,x1,y1")) {
					return false;
				}
				std::array<float, 4> values{};
				for (std::size_t i = 0; i < values.size(); ++i) {
					const std::optional<float> value = parseFloat(fields[i + 1]);
					if (!value) {
						return fail("non-numeric coordinates");
					}
					values.at(i) = *value;
				}
				const glm::vec2 from{values[0], values[1]};
				const glm::vec2 to{values[2], values[3]};
				const auto		push = [&](Type eventType, glm::vec2 position) {
					 InputEvent event{.device = kMouse, .position = position};
					 event.type = eventType;
					 event.mouseButton = sitka::MouseButton::Left;
					 event.mods = eventType == Type::PointerMove ? 0 : mods;
					 out.push_back(event);
				};
				enterWindow(out);
				push(Type::PointerMove, from);
				push(Type::PointerDown, from);
				for (int step = 1; step <= kDragSteps; ++step) {
					push(Type::PointerMove, from + ((to - from) * (static_cast<float>(step) / static_cast<float>(kDragSteps))));
				}
				push(Type::PointerUp, to);
				return true;
			}

			bool key(Type type, std::vector<InputEvent>& out) {
				if (fields.size() < 2 || fields[1].empty()) {
					return fail("key event requires a key name (e.g. keydown,R)");
				}
				if (!fieldCount(2, 2, "keydown,<key> or keyup,<key>")) {
					return false;
				}
				const std::optional<Key> found = keyFromName(fields[1]);
				if (!found) {
					return fail("unknown key '" + std::string(fields[1]) + "'");
				}
				const std::uint8_t bit = modifierBit(*found);
				mods = static_cast<std::uint8_t>(type == Type::KeyDown ? mods | bit : mods & ~bit);
				out.push_back({.type = type, .device = kKeyboard, .mods = mods, .key = *found});
				return true;
			}

			bool character(std::vector<InputEvent>& out) {
				if (!fieldCount(2, 2, "char,<codepoint>")) {
					return false;
				}
				const std::optional<char32_t> codepoint = parseCodepoint(fields[1]);
				if (!codepoint) {
					return fail("a codepoint is a Unicode scalar value, decimal or hex after 0x or U+");
				}
				out.push_back({.type = Type::Char, .device = kKeyboard, .codepoint = *codepoint});
				return true;
			}

			// vpad<n>, which must be connected unless this is its connect.
			std::optional<int> virtualPad(std::string_view name) {
				int vpad = -1;
				if (name.starts_with("vpad")) {
					const std::string_view digits = name.substr(4);
					const auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), vpad);
					if (digits.empty() || ec != std::errc{} || end != digits.data() + digits.size()) {
						vpad = -1;
					}
				}
				if (vpad < 0 || vpad >= sitka::kMaxVirtualGamepads) {
					fail("unknown device '" + std::string(name) + "' (expected vpad0 to vpad3)");
					return std::nullopt;
				}
				return vpad;
			}

			static DeviceId padDevice(int vpad) {
				return {.kind = DeviceKind::Gamepad, .index = static_cast<std::uint8_t>(sitka::kMaxRealGamepads + vpad)};
			}

			bool connectedPad(std::string_view name, int& vpad) {
				const std::optional<int> found = virtualPad(name);
				if (!found) {
					return false;
				}
				vpad = *found;
				if (!pads[static_cast<std::size_t>(vpad)]) {
					return fail(std::string(name) + " isn't connected (connect," + std::string(name) + " first)");
				}
				return true;
			}

			bool padButton(std::vector<InputEvent>& out) {
				int vpad = 0;
				if (!fieldCount(4, 4, "pad,vpad<n>,<button>,down|up") || !connectedPad(fields[1], vpad)) {
					return false;
				}
				const std::optional<std::size_t> button = indexOfName(kButtonNames, fields[2]);
				if (!button) {
					return fail("unknown pad button '" + std::string(fields[2]) + "'");
				}
				if (fields[3] != "down" && fields[3] != "up") {
					return fail("a pad button goes down or up");
				}
				out.push_back(
					{.type = fields[3] == "down" ? Type::ButtonDown : Type::ButtonUp,
					 .device = padDevice(vpad),
					 .button = static_cast<sitka::GamepadButton>(*button)}
				);
				return true;
			}

			bool padAxis(std::vector<InputEvent>& out) {
				int vpad = 0;
				if (!fieldCount(4, 4, "axis,vpad<n>,<axis>,<value>") || !connectedPad(fields[1], vpad)) {
					return false;
				}
				const std::optional<std::size_t> axis = indexOfName(kAxisNames, fields[2]);
				if (!axis) {
					return fail("unknown pad axis '" + std::string(fields[2]) + "'");
				}
				const std::optional<float> value = parseFloat(fields[3]);
				if (!value || *value < -1.0F || *value > 1.0F) {
					return fail("an axis value is a number from -1 to 1");
				}
				out.push_back(
					{.type = Type::Axis, .device = padDevice(vpad), .axis = static_cast<sitka::GamepadAxis>(*axis), .value = *value}
				);
				return true;
			}

			bool connection(bool connect, std::vector<InputEvent>& out) {
				if (!fieldCount(2, 2, connect ? "connect,vpad<n>" : "disconnect,vpad<n>")) {
					return false;
				}
				const std::optional<int> vpad = virtualPad(fields[1]);
				if (!vpad) {
					return false;
				}
				bool& connected = pads[static_cast<std::size_t>(*vpad)];
				if (connected == connect) {
					return fail(std::string(fields[1]) + (connect ? " is already connected" : " isn't connected"));
				}
				connected = connect;
				out.push_back({.type = connect ? Type::DeviceConnected : Type::DeviceDisconnected, .device = padDevice(*vpad)});
				return true;
			}

			VirtualPads&				  pads;
			std::uint8_t&				  mods;
			std::vector<std::string_view> fields;
		};

	} // namespace

	ParsedInput parseInputEvents(std::span<const std::string> evs, InjectedDevices& devices) {
		ParsedInput		parsed;
		InjectedDevices after = devices;
		Parser			parser(after);
		for (const std::string& ev : evs) {
			if (!parser.parse(ev, parsed.events)) {
				return {.error = std::move(parser.error), .failed = ev};
			}
		}
		devices = after;
		return parsed;
	}

} // namespace app::detail
